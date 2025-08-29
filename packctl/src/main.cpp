#include <iostream>
#include <string>
#include <filesystem>
#include <cstdlib>
#include <vector>
#include <argparse.hpp>

int cmd_build(const std::string& in_dir, const std::string& out_file);
int cmd_build_sign(const std::string& in_dir, const std::string& out_file, const std::string& key_path);
int cmd_verify(const std::string& file);
int cmd_mount(const std::string& file, const std::string& target);

int main(int argc, char** argv) {
	auto args = tinyarg::parse(argc, argv);
	if (args.positionals.empty()) {
		std::cerr<<"Usage: packctl <build|verify|mount> [--in DIR] [--out FILE] [--file FILE] [--target DIR] [--sign key.pem]\n";
		return 2;
	}
	std::string sub = args.positionals[0];
	if (sub == "build") {
		std::string in_dir = tinyarg::get(args, "in", "./samples/docs");
		std::string out_file = tinyarg::get(args, "out", "./dist/wiki.pack");
		std::string sign_key = tinyarg::get(args, "sign", "");
		if (!sign_key.empty()) return cmd_build_sign(in_dir, out_file, sign_key);
		return cmd_build(in_dir, out_file);
	} else if (sub == "verify") {
		std::string file = tinyarg::get(args, "file", "./dist/wiki.pack");
		return cmd_verify(file);
	} else if (sub == "mount") {
		std::string file = tinyarg::get(args, "file", "./dist/wiki.pack");
		std::string target = tinyarg::get(args, "target", "/mnt/wiki");
		return cmd_mount(file, target);
	}
	std::cerr<<"Unknown subcommand: "<<sub<<"\n";
	return 2;
}
