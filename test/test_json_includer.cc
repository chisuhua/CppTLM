// test/test_json_includer.cc
#include <cstdlib>
#include <fstream>
#include "catch_amalgamated.hpp"
#include "utils/json_includer.hh"

TEST_CASE("JsonIncluderTest IncludeMergesContent", "[json][includer]") {
    // 创建临时目录和文件
    system("mkdir -p tmp/configs");
    std::ofstream base("tmp/configs/base.json");
    base << R"({
        "include": "common.json",
        "extra": "value"
    })";
    base.close();

    std::ofstream common("tmp/configs/common.json");
    common << R"({
        "modules": [
            { "name": "cpu0", "type": "MockSim" },
            { "name": "l1", "type": "MockSim" }
        ],
        "connections": [
            { "src": "cpu0", "dst": "l1", "latency": 2 }
        ]
    })";
    common.close();

    json config = JsonIncluder::loadAndInclude(std::string("tmp/configs/base.json"));

    REQUIRE(config.contains("modules"));
    REQUIRE(config.contains("connections"));
    REQUIRE(config.contains("extra"));

    REQUIRE(config["modules"].size() == 2);
    REQUIRE(config["connections"][0]["src"] == "cpu0");
    REQUIRE(config["extra"] == "value");

    // 清理临时文件
    system("rm -rf tmp");
}

TEST_CASE("JsonIncluderTest RelativePathResolution", "[json][includer]") {
    // 创建临时目录和文件
    system("mkdir -p tmp/configs");
    std::ofstream base("tmp/configs/base.json");
    base << R"({
        "include": "common.json"
    })";
    base.close();

    std::ofstream common("tmp/configs/common.json");
    common << R"({
        "modules": [
            { "name": "cpu0", "type": "MockSim" }
        ]
    })";
    common.close();

    json config = JsonIncluder::loadAndInclude(std::string("tmp/configs/base.json"));
    REQUIRE(config["modules"][0]["name"] == "cpu0");

    // 清理临时文件
    system("rm -rf tmp");
}
TEST_CASE("JsonIncluderTest CyclicIncludeRejected", "[json][includer]") {
    system("mkdir -p /tmp/opencode/ji_test");
    {
        std::ofstream a("/tmp/opencode/ji_test/a.json");
        a << R"({ "include": "b.json" })";
    }
    {
        std::ofstream b("/tmp/opencode/ji_test/b.json");
        b << R"({ "include": "a.json" })";
    }
    REQUIRE_THROWS_WITH(
        JsonIncluder::loadAndInclude(std::string("/tmp/opencode/ji_test/a.json")),
        Catch::Matchers::ContainsSubstring("cyclic include detected"));
    system("rm -rf /tmp/opencode/ji_test");
}

TEST_CASE("JsonIncluderTest IncludeDepthLimitRejected", "[json][includer]") {
    // 深度上限常数 32；构造 34 层 include 链（0 -> 1 -> ... -> 33）
    system("mkdir -p /tmp/opencode/ji_depth");
    for (int i = 0; i < 34; ++i) {
        std::ofstream f("/tmp/opencode/ji_depth/f" + std::to_string(i) + ".json");
        if (i + 1 < 34) {
            f << "{ \"include\": \"f" + std::to_string(i + 1) + ".json\" }";
        } else {
            f << "{ \"modules\": [] }";
        }
    }
    REQUIRE_THROWS_WITH(
        JsonIncluder::loadAndInclude(std::string("/tmp/opencode/ji_depth/f0.json")),
        Catch::Matchers::ContainsSubstring("include depth limit exceeded"));
    system("rm -rf /tmp/opencode/ji_depth");
}

TEST_CASE("JsonIncluderTest JsonObjectOverloadCycleRejected", "[json][includer]") {
    system("mkdir -p /tmp/opencode/ji_obj");
    {
        std::ofstream a("/tmp/opencode/ji_obj/a.json");
        a << R"({ "include": "b.json" })";
    }
    {
        std::ofstream b("/tmp/opencode/ji_obj/b.json");
        b << R"({ "include": "a.json" })";
    }
    json obj{{"include", "/tmp/opencode/ji_obj/a.json"}};
    REQUIRE_THROWS_WITH(
        JsonIncluder::loadAndInclude(obj),
        Catch::Matchers::ContainsSubstring("cyclic include detected"));
    system("rm -rf /tmp/opencode/ji_obj");
}
