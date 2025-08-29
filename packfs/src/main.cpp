#define FUSE_USE_VERSION 30
#include "fs.hpp"
#include <argparse.hpp>
#include <iostream>
#include <vector>
#include <cstring>

#ifdef PACKFS_HAVE_FUSE3
#include <fuse3/fuse.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#ifdef __linux__
#include <fcntl.h>
#include <linux/fadvise.h>
#endif
#endif

static FsState g_state;

#ifdef PACKFS_HAVE_FUSE3
static int fs_getattr(const char* path, struct stat* st, struct fuse_file_info* fi) {
	(void)fi;
	memset(st, 0, sizeof(*st));
	std::string p(path);
	if (p == "/" ) {
		st->st_mode = S_IFDIR | 0555;
		st->st_nlink = 2;
		st->st_ino = 1;
		return 0;
	}
	if (p == "/.packfs" || p == "/.packfs/") {
		st->st_mode = S_IFDIR | 0555; st->st_nlink = 2; st->st_ino = 2; return 0;
	}
	if (p == "/.packfs/info.json") {
		st->st_mode = S_IFREG | 0444; st->st_nlink = 1; st->st_size = (off_t)g_state.info_json.size(); st->st_ino = 3; return 0;
	}
	auto it = g_state.path_to_index.find(p);
	if (it == g_state.path_to_index.end()) return -ENOENT;
	auto& f = g_state.files[it->second];
	st->st_mode = S_IFREG | 0444;
	st->st_nlink = 1;
	st->st_size = (off_t)f.size;
	st->st_ino = (ino_t)stable_inode_for(p);
	return 0;
}

static int fs_readdir(const char* path, void* buf, fuse_fill_dir_t filler, off_t off, struct fuse_file_info* fi, enum fuse_readdir_flags flags) {
	(void)off; (void)fi; (void)flags;
	std::string p(path);
	if (p == "/") {
		filler(buf, ".", nullptr, 0, (fuse_fill_dir_flags)0);
		filler(buf, "..", nullptr, 0, (fuse_fill_dir_flags)0);
		filler(buf, ".packfs", nullptr, 0, (fuse_fill_dir_flags)0);
		for (auto& f : g_state.files) {
			std::string rel = f.path.size()>0 && f.path[0]=='/' ? f.path.substr(1) : f.path;
			size_t slash = rel.find('/');
			std::string name = slash==std::string::npos ? rel : rel.substr(0, slash);
			filler(buf, name.c_str(), nullptr, 0, (fuse_fill_dir_flags)0);
		}
		return 0;
	}
	if (p == "/.packfs") {
		filler(buf, ".", nullptr, 0, (fuse_fill_dir_flags)0);
		filler(buf, "..", nullptr, 0, (fuse_fill_dir_flags)0);
		filler(buf, "info.json", nullptr, 0, (fuse_fill_dir_flags)0);
		return 0;
	}
	return -ENOENT;
}

static int fs_open(const char* path, struct fuse_file_info* fi) {
	std::string p(path);
	if (p == "/.packfs/info.json") { fi->fh = (uint64_t)-1; return 0; }
	auto it = g_state.path_to_index.find(p);
	if (it == g_state.path_to_index.end()) return -ENOENT;
	fi->fh = (uint64_t)it->second;
	return 0;
}

static int fs_read(const char* path, char* buf, size_t size, off_t off, struct fuse_file_info* fi) {
	std::string p(path);
	if (p == "/.packfs/info.json") {
		if ((uint64_t)off >= g_state.info_json.size()) return 0;
		size_t to_read = size; if (to_read > g_state.info_json.size() - (size_t)off) to_read = g_state.info_json.size() - (size_t)off;
		memcpy(buf, g_state.info_json.data() + off, to_read);
		return (int)to_read;
	}
	size_t idx = (size_t)fi->fh;
	if (idx >= g_state.files.size()) return -ENOENT;
	auto& be = g_state.table[idx];
	if ((uint64_t)off >= be.size) return 0;
	size_t to_read = (size < (be.size - (uint64_t)off)) ? size : (size_t)(be.size - (uint64_t)off);
#ifdef __linux__
	if (to_read > 1<<20) posix_fadvise(g_state.fd, (off_t)(be.offset + (uint64_t)off), to_read, POSIX_FADV_SEQUENTIAL);
#endif
	ssize_t r = ::pread(g_state.fd, buf, to_read, (off_t)(be.offset + (uint64_t)off));
	if (r < 0) return -EIO;
	return (int)r;
}

static fuse_operations make_ops() {
	fuse_operations o{};
	o.getattr = fs_getattr;
	o.readdir = fs_readdir;
	o.open = fs_open;
	o.read = fs_read;
	return o;
}
#endif

int main(int argc, char** argv) {
	auto a = tinyarg::parse(argc, argv);
	std::string file = tinyarg::get(a, "file", "./dist/wiki.pack");
	std::string target = tinyarg::get(a, "target", "/mnt/wiki");
	std::string require = tinyarg::get(a, "require-signed", "1");
	g_state.require_signed = (require != "0");
	if (!load_pack(file, g_state)) { std::cerr<<"Failed to load pack: "<<file<<"\n"; return 1; }
	if (g_state.require_signed && (!g_state.signed_present || !g_state.signed_ok)) {
		std::cerr<<"Pack signature missing or invalid; refusing to mount. Use --require-signed 0 to bypass."<<"\n";
		return 1;
	}
	if (!g_state.require_signed) {
		std::cerr<<"WARNING: mounting unsigned/invalid pack."<<"\n";
	}
#ifndef PACKFS_HAVE_FUSE3
	std::cerr<<"FUSE not available on this platform.\n";
	return 1;
#else
	auto ops = make_ops();
	std::vector<char*> fuse_argv;
	fuse_argv.push_back(argv[0]);
	std::string fg = "-f"; // foreground
	fuse_argv.push_back(const_cast<char*>(fg.c_str()));
	fuse_argv.push_back(const_cast<char*>(target.c_str()));
	int fargc = (int)fuse_argv.size();
	return fuse_main(fargc, fuse_argv.data(), &ops, nullptr);
#endif
}
