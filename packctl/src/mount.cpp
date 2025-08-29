#include <string>
#include <vector>
#include <iostream>
#include <filesystem>
#include <chrono>
#include <thread>
#include <cstdlib>

#ifdef _WIN32
// Mount not supported on Windows in this sample
#endif

static std::string find_packfs_binary() {
	// Prefer local build path, then PATH
	namespace fs = std::filesystem;
	std::vector<std::string> candidates = {
		"./build/packfs/packfs",
		"build/packfs/packfs",
		"packfs"
	};
	for (auto& c : candidates) {
		fs::path p(c);
		std::error_code ec; if (fs::exists(p, ec)) return p.generic_string();
	}
	return "packfs";
}

int cmd_mount(const std::string& file, const std::string& target) {
#ifndef _WIN32
	// Ensure mount target exists
	namespace fs = std::filesystem;
	std::error_code ec;
	fs::create_directories(target, ec);
	std::string packfs_bin = find_packfs_binary();
	std::string cmd = packfs_bin + " --file \"" + file + "\" --target \"" + target + "\" &";
	int rc = std::system(cmd.c_str());
	if (rc != 0) { std::cerr<<"Failed to launch packfs (rc="<<rc<<")\n"; return 1; }
	// Wait for mount: poll directory to become accessible
	for (int i=0;i<100;++i) {
		std::error_code ec2; auto it = fs::directory_iterator(target, ec2);
		if (!ec2) { std::cout<<target<<"\n"; return 0; }
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
	std::cerr<<"Mount did not appear: "<<target<<"\n";
	return 1;
#else
	std::cerr<<"mount is not supported on Windows in this build\n";
	return 1;
#endif
}
