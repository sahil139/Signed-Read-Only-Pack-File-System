#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <cstdio>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>

struct MMapFile {
	int fd = -1;
	bool open(const std::string& path) {
		fd = ::open(path.c_str(), O_RDONLY);
		return fd >= 0;
	}
	void close() { if (fd>=0) { ::close(fd); fd=-1; } }
	bool read_at(uint64_t off, void* buf, size_t n) const {
		ssize_t r = ::pread(fd, buf, n, (off_t)off);
		return r == (ssize_t)n;
	}
};
