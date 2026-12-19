// include/utils/json_includer.hh
#ifndef JSON_INCLUDER_HH
#define JSON_INCLUDER_HH

#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

using json = nlohmann::json;

class JsonIncluder {
public:
    static json loadAndInclude(const std::string& filename) {
        std::set<std::string> stack;
        return loadAndIncludeImpl(filename, stack, 0);
    }

    // 重载：直接处理 json 对象
    static json loadAndInclude(const json& config) {
        json result = config;
        std::set<std::string> stack;
        processIncludesJson(result, stack, 0);
        return result;
    }

private:
    static constexpr int kMaxIncludeDepth = 32;

    static std::string normalize_path(const std::string& p) {
        std::error_code ec;
        auto canon = std::filesystem::weakly_canonical(p, ec);
        return ec ? p : canon.string();
    }

    static json loadAndIncludeImpl(const std::string& filename,
                                   std::set<std::string>& stack, int depth) {
        if (depth > kMaxIncludeDepth) {
            throw std::runtime_error("include depth limit exceeded: " + filename);
        }
        const std::string key = normalize_path(filename);
        if (!stack.insert(key).second) {
            throw std::runtime_error("cyclic include detected: " + filename);
        }
        std::ifstream f(filename);
        if (!f.is_open()) {
            stack.erase(key);
            throw std::runtime_error("Cannot open config file: " + filename);
        }
        std::stringstream buffer;
        buffer << f.rdbuf();
        json root = json::parse(buffer.str());

        processIncludes(root, filename, stack, depth);
        stack.erase(key);
        return root;
    }

    static void processIncludes(json& node, const std::string& base_path,
                                std::set<std::string>& stack, int depth) {
        if (node.is_object()) {
            if (node.contains("include")) {
                std::string include_file = node["include"].get<std::string>();
                std::string dir = base_path.substr(0, base_path.find_last_of("/\\") + 1);
                json included = loadAndIncludeImpl(dir + include_file, stack, depth + 1);

                for (auto& [key, value] : included.items()) {
                    if (!node.contains(key)) {
                        node[key] = value;
                    }
                }
                node.erase("include");
            }

            for (auto& [key, value] : node.items()) {
                processIncludes(value, base_path, stack, depth);
            }
        } else if (node.is_array()) {
            for (auto& item : node) {
                processIncludes(item, base_path, stack, depth);
            }
        }
    }
    
    // 处理 json 对象中的 include
    static void processIncludesJson(json& node, std::set<std::string>& stack, int depth) {
        if (node.is_object()) {
            if (node.contains("include")) {
                std::string include_file = node["include"].get<std::string>();
                json included = loadAndIncludeImpl(include_file, stack, depth + 1);
                for (auto& [key, value] : included.items()) {
                    if (!node.contains(key)) node[key] = value;
                }
                node.erase("include");
            }
            for (auto& [key, value] : node.items()) {
                if (value.is_object() || value.is_array()) {
                    processIncludesJson(value, stack, depth);
                }
            }
        } else if (node.is_array()) {
            for (auto& item : node) {
                if (item.is_object() || item.is_array()) {
                    processIncludesJson(item, stack, depth);
                }
            }
        }
    }
};

#endif // JSON_INCLUDER_HH
