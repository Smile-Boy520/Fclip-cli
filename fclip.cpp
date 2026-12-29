#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

struct Entry {
    std::string mode;
    std::string src;
    std::string name;
};

static std::string cache_dir() {
    const char* xdg = std::getenv("XDG_CACHE_HOME");
    if (xdg && *xdg) return xdg;
    const char* home = std::getenv("HOME");
    if (!home) home = ".";
    return std::string(home) + "/.cache";
}

static fs::path base_dir() { return fs::path(cache_dir()) / "fclip"; }
static fs::path clip_file() { return base_dir() / "clipboard"; }
static fs::path store_dir() { return base_dir() / "store"; }

static std::string gen_id() {
    static std::random_device rd;
    static std::mt19937_64 gen(rd());
    static std::uniform_int_distribution<unsigned long long> dis;
    std::ostringstream oss;
    oss << std::hex << dis(gen) << dis(gen);
    return oss.str();
}

static void usage() {
    std::cout <<
        "  fclip copy <path...>   snapshot paths into clipboard (copy mode)\n"
        "  fclip cut  <path...>   put paths into clipboard (cut mode)\n"
        "  fclip paste [num]      paste all, or only the num-th item, into current directory\n"
        "  fclip list             show clipboard contents\n"
        "  fclip clear            clear clipboard\n"
        "  fclip -h, --help       show this help\n";
}

static void die_usage(const std::string& msg) {
    std::cerr << "error: " << msg << "\n";
    std::cerr << "Run 'fclip --help' for usage.\n";
    std::exit(1);
}

static std::vector<Entry> read_entries() {
    std::vector<Entry> v;
    std::ifstream in(clip_file());
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        auto t1 = line.find('\t');
        if (t1 == std::string::npos) continue;
        auto t2 = line.find('\t', t1 + 1);
        if (t2 == std::string::npos) continue;
        Entry e;
        e.mode = line.substr(0, t1);
        e.src = line.substr(t1 + 1, t2 - t1 - 1);
        e.name = line.substr(t2 + 1);
        v.push_back(e);
    }
    return v;
}

static void write_entries(const std::vector<Entry>& v) {
    fs::create_directories(base_dir());
    std::ofstream out(clip_file(), std::ios::trunc);
    for (const auto& e : v) {
        out << e.mode << '\t' << e.src << '\t' << e.name << '\n';
    }
}

static void clear_all() {
    std::error_code ec;
    fs::remove_all(base_dir(), ec);
    fs::create_directories(base_dir());
    fs::create_directories(store_dir());
}

static void move_entry(const fs::path& src, const fs::path& dest) {
    std::error_code ec;
    fs::rename(src, dest, ec);
    if (!ec) return;

    fs::copy(src, dest, fs::copy_options::recursive);
    fs::remove_all(src);
}

int main(int argc, char** argv) {
    fs::create_directories(store_dir());

    if (argc < 2) die_usage("missing command");

    std::string cmd = argv[1];

    if (cmd == "-h" || cmd == "--help") {
        usage();
        return 0;
    }

    if (cmd == "copy" || cmd == "cut") {
        if (argc < 3) die_usage("fclip " + cmd + " requires at least one path");

        std::vector<Entry> entries;

        if (cmd == "copy") {
            for (int i = 2; i < argc; ++i) {
                std::error_code ec;
                if (!fs::exists(argv[i], ec)) {
                    std::cerr << "error: no such file or directory: " << argv[i] << "\n";
                    return 1;
                }
            }

            clear_all();

            for (int i = 2; i < argc; ++i) {
                fs::path p(argv[i]);
                std::string name = p.filename().string();
                if (name.empty()) name = "item";
                std::string id = gen_id();
                fs::path dst_dir = store_dir() / id;
                fs::create_directories(dst_dir);
                fs::path dst = dst_dir / name;

                try {
                    fs::copy(p, dst, fs::copy_options::recursive);
                } catch (const std::exception& ex) {
                    std::cerr << "error: snapshot failed: " << name
                              << ": " << ex.what() << "\n";
                    return 1;
                }

                entries.push_back({"copy", dst.string(), name});
            }
        } else {
            std::vector<fs::path> abs_paths;

            for (int i = 2; i < argc; ++i) {
                std::error_code ec;
                fs::path abs = fs::canonical(argv[i], ec);
                if (ec) {
                    std::cerr << "error: cannot resolve path: " << argv[i] << "\n";
                    return 1;
                }
                abs_paths.push_back(abs);
            }

            clear_all();

            for (const auto& abs : abs_paths) {
                std::string name = abs.filename().string();
                if (name.empty()) name = "item";
                entries.push_back({"cut", abs.string(), name});
            }
        }

        write_entries(entries);
        std::cout << "clipboard: " << cmd << ", " << entries.size() << " item(s)\n";
        return 0;
    }

    if (cmd == "paste") {
        std::vector<Entry> entries = read_entries();
        if (entries.empty()) {
            std::cerr << "clipboard is empty\n";
            return 1;
        }

        std::size_t total = entries.size();
        std::size_t idx = 0;

        if (argc > 3) die_usage("fclip paste takes at most one argument");

        if (argc == 3) {
            std::string s = argv[2];
            if (s.empty()) die_usage("paste index must be a positive integer: " + s);
            for (char c : s) {
                if (!std::isdigit(static_cast<unsigned char>(c))) {
                    die_usage("paste index must be a positive integer: " + s);
                }
            }

            long long n = 0;
            try {
                n = std::stoll(s);
            } catch (...) {
                die_usage("paste index must be a positive integer: " + s);
            }

            if (n < 1 || static_cast<std::size_t>(n) > total) {
                die_usage("paste index out of range (1-" +
                          std::to_string(total) + "): " + s);
            }

            idx = static_cast<std::size_t>(n);
        }

        std::vector<Entry> remaining;
        fs::path cwd = fs::current_path();

        for (std::size_t i = 0; i < entries.size(); ++i) {
            const Entry& e = entries[i];
            std::size_t human = i + 1;

            if (idx != 0 && human != idx) {
                remaining.push_back(e);
                continue;
            }

            fs::path dest = cwd / e.name;
            std::error_code ec;

            if (fs::exists(dest, ec)) {
                std::cerr << "skip existing: " << e.name << "\n";
                remaining.push_back(e);
                continue;
            }

            try {
                fs::path src(e.src);

                if (!fs::exists(src, ec)) {
                    std::cerr << "error: missing source, removed from clipboard: "
                              << e.name << "\n";
                    continue;
                }

                if (e.mode == "copy") {
                    fs::copy(src, dest, fs::copy_options::recursive);
                    std::cout << "copied: " << e.name << "\n";
                    remaining.push_back(e);
                } else {
                    move_entry(src, dest);
                    std::cout << "moved: " << e.name << "\n";
                }
            } catch (const std::exception& ex) {
                std::cerr << "error: " << e.name << ": " << ex.what() << "\n";
                remaining.push_back(e);
            }
        }

        if (remaining.empty()) {
            clear_all();
        } else {
            write_entries(remaining);
        }

        return 0;
    }

    if (cmd == "list") {
        std::vector<Entry> entries = read_entries();
        if (entries.empty()) {
            std::cout << "clipboard is empty\n";
            return 0;
        }

        for (std::size_t i = 0; i < entries.size(); ++i) {
            const Entry& e = entries[i];
            std::cout << (i + 1) << "  " << e.mode << "  " << e.name;
            if (e.mode == "cut") std::cout << "  " << e.src;
            std::cout << "\n";
        }

        return 0;
    }

    if (cmd == "clear") {
        clear_all();
        std::cout << "clipboard cleared\n";
        return 0;
    }

    die_usage("unknown command: " + cmd);
}
