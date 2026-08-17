#pragma once
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

// Tiny --key value / --key=value parser. Flags without a value become "true".
class Cli {
public:
    Cli(int argc, char** argv) {
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            if (a.rfind("--", 0) != 0) { pos_.push_back(a); continue; }
            std::string key = a.substr(2), val;
            auto eq = key.find('=');
            if (eq != std::string::npos)      { val = key.substr(eq + 1); key = key.substr(0, eq); }
            else if (i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0) val = argv[++i];
            else val = "true";
            opts_[key] = val;
        }
    }
    bool has(const std::string& k) const { return opts_.count(k) != 0; }
    std::string get(const std::string& k, const std::string& d = "") const {
        auto it = opts_.find(k); return it == opts_.end() ? d : it->second;
    }
    long getInt(const std::string& k, long d) const {
        auto it = opts_.find(k); if (it == opts_.end()) return d;
        try { return std::stol(it->second); }
        catch (...) { throw std::invalid_argument("--" + k + " expects an integer, got '" + it->second + "'"); }
    }
    double getDouble(const std::string& k, double d) const {
        auto it = opts_.find(k); if (it == opts_.end()) return d;
        try { return std::stod(it->second); }
        catch (...) { throw std::invalid_argument("--" + k + " expects a number, got '" + it->second + "'"); }
    }
    const std::vector<std::string>& positional() const { return pos_; }
private:
    std::map<std::string, std::string> opts_;
    std::vector<std::string> pos_;
};
