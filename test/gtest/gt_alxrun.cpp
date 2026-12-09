// Copyright (c) 2026 AlexisVon
// SPDX-License-Identifier: Apache-2.0

#include "ajson.h"
#include "block.h"
#include "config.h"
#include "kernel.h"
#include "registry.h"

#include <gtest/gtest.h>

#include <string>

using alx::json_doc;
using alx::json_object;
using alx::script::error_type;

namespace {

    class AlxRunTest : public ::testing::Test {
    protected:
        static void SetUpTestSuite() { kernel::set_own_wall(false); }
        static void TearDownTestSuite() { kernel::shutdown(); }

        kernel::result exec(const std::string& _code, const std::string& _data_json = "{}") {
            std::string code = _code;
            json_object data;
            if (_data_json != "{}") {
                bool ok = false;
                data = json_doc::from_json(_data_json, &ok);
                EXPECT_TRUE(ok);
            }
            return kernel::run(code, data);
        }
    };

    // --- kernel ---

    TEST_F(AlxRunTest, ParseWallSecondsBounds) {
        uint32_t s = 99;
        EXPECT_FALSE(kernel::parse_wall_seconds("", s));
        EXPECT_FALSE(kernel::parse_wall_seconds("0", s));
        EXPECT_FALSE(kernel::parse_wall_seconds("-1", s));
        EXPECT_FALSE(kernel::parse_wall_seconds("1a", s));
        EXPECT_FALSE(kernel::parse_wall_seconds("1000000000", s));
        EXPECT_FALSE(kernel::parse_wall_seconds(std::to_string(config::kMaxSeconds + 1), s));
        EXPECT_EQ(s, 99u);

        EXPECT_TRUE(kernel::parse_wall_seconds("1", s));
        EXPECT_EQ(s, 1u);
        EXPECT_TRUE(kernel::parse_wall_seconds(std::to_string(config::kMaxSeconds), s));
        EXPECT_EQ(s, static_cast<uint32_t>(config::kMaxSeconds));
    }

    TEST_F(AlxRunTest, MemoryLimitMatchesConfig) {
        EXPECT_EQ(kernel::memory_limit_bytes(), static_cast<size_t>(config::kMemMb) << 20);
    }

    TEST_F(AlxRunTest, RunDataBindingAndResetIsolation) {
        auto r1 = exec("var leak = 42; return x + y;", R"({"x": 10, "y": 20})");
        EXPECT_EQ(r1.error, error_type::NoError);
        ASSERT_TRUE(r1.has_value);
        EXPECT_EQ(r1.value.to_intg(), 30);

        auto r2 = exec("return leak;");
        EXPECT_EQ(r2.error, error_type::NameError);
    }

    TEST_F(AlxRunTest, NonJsonReturnRefusedLoudly) {
        auto r_handle = exec("var h = $fs_istream(\"test/fixture.txt\"); return h;");
        EXPECT_NE(r_handle.error, error_type::NoError);
        EXPECT_FALSE(r_handle.has_value);
    }

    TEST_F(AlxRunTest, OutputDefaultAndCustomSink) {
        auto r1 = exec("$io_print(\"hello\", 42); return 1;");
        EXPECT_EQ(r1.error, error_type::NoError);
        EXPECT_EQ(r1.output, "hello42\n");

        std::string captured;
        auto sink = [](void* _ud, const char* _data, size_t _size) {
            if (_size) static_cast<std::string*>(_ud)->append(_data, _size);
        };
        kernel::set_output(&captured, sink);
        auto r2 = exec("$io_print(\"streamed\"); return 2;");
        kernel::set_output(nullptr, nullptr);
        EXPECT_EQ(r2.error, error_type::NoError);
        EXPECT_TRUE(r2.output.empty());
        EXPECT_EQ(captured, "streamed\n");
    }

    TEST_F(AlxRunTest, WatchdogInterruptsInfiniteLoop) {
        kernel::set_wall_seconds(1);
        auto r = exec("while (true) {}");
        kernel::set_wall_seconds(kernel::kDefaultSeconds);
        EXPECT_EQ(r.error, error_type::InterruptedError);
    }

    // --- registry ---

    TEST_F(AlxRunTest, RegistrySurfacesAndFacets) {
        const auto& full = registry::document();
        EXPECT_GT(full.size(), 80u);

        auto idx = registry::index();
        EXPECT_TRUE(idx.contain("_clans"));
        EXPECT_TRUE(idx.contain("_labels"));
        EXPECT_FALSE(registry::clans_line().empty());

        auto by_clan = registry::document("str");
        EXPECT_TRUE(by_clan.contain("str_split(s: string, delim: string): vec"));
        EXPECT_FALSE(by_clan.contain("vec_push(v: vec, val: any): vec"));

        auto by_facet = registry::document("file");
        EXPECT_TRUE(by_facet.contain("fs_read(path: string): string"));
        EXPECT_TRUE(by_facet.contain("io_read(h: handle, ofst?: int, len?: int): string"));

        auto by_lit = registry::document("[null]");
        EXPECT_TRUE(by_lit.contain("x[null]=size"));

        auto by_rm = registry::document("remove");
        EXPECT_TRUE(by_rm.contain("remove x[i]"));
        EXPECT_FALSE(by_rm.contain("remove x"));

        std::string brief = registry::brief();
        EXPECT_NE(brief.find("remove x[i]"), std::string::npos);
        EXPECT_EQ(brief.find("delete "), std::string::npos);
    }

    TEST_F(AlxRunTest, RegistryDemoExecutesCleanly) {
        auto r = exec(registry::demo(), registry::demo_data());
        EXPECT_EQ(r.error, error_type::NoError);
        ASSERT_TRUE(r.has_value);
        EXPECT_EQ(json_doc::to_string(r.value, true), R"(["eu 80.25","us 120.50"])");
    }

    // --- capability boundaries ---

    TEST_F(AlxRunTest, CapabilityCoreBoundaries) {
        auto r_str = exec("return $str_split(\"a,b,c\", \",\");");
        EXPECT_EQ(r_str.error, error_type::NoError);
        EXPECT_EQ(json_doc::to_string(r_str.value, true), R"(["a","b","c"])");

        auto r_rm = exec("var v = [1, 2, 3]; remove v[1]; return v;");
        EXPECT_EQ(r_rm.error, error_type::NoError);
        EXPECT_EQ(json_doc::to_string(r_rm.value, true), "[1,3]");

        auto r_rm_var = exec("var x = 1; remove x;");
        EXPECT_EQ(r_rm_var.error, error_type::TypeError);

        auto r_hash = exec("return $hash_sha256(\"abc\");");
        EXPECT_EQ(r_hash.error, error_type::NoError);
        EXPECT_EQ(r_hash.value.to_string(),
                  "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

        auto r_json = exec("var m = $json_parse(\"{\\\"k\\\":1}\"); return m.k;");
        EXPECT_EQ(r_json.error, error_type::NoError);
        EXPECT_EQ(r_json.value.to_intg(), 1);
    }

    TEST_F(AlxRunTest, RegexRedosAndInvalidPattern) {
        auto r_bad = exec("return $regex_valid(\"(\");");
        EXPECT_EQ(r_bad.error, error_type::NoError);
        EXPECT_FALSE(r_bad.value.to_bool());

        // Catastrophic backtracking must terminate cleanly under PCRE2 match_limit, never hang.
        auto r_redos =
            exec("return $regex_match(\"(a|aa)+b\", \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa!\");");
        EXPECT_EQ(r_redos.error, error_type::NoError);
        EXPECT_FALSE(r_redos.value.to_bool());
    }

    TEST_F(AlxRunTest, FsWallRejectsTraversalAndSecrets) {
        auto r_outside = exec("return $fs_read(\"/etc/passwd\");");
        EXPECT_NE(r_outside.error, error_type::NoError);

        auto r_git = exec("return $fs_read(\".git/HEAD\");");
        EXPECT_NE(r_git.error, error_type::NoError);

        auto r_ok = exec("var h = $fs_istream(\"test/fixture.txt\"); var s = $io_read(h, 0, 5); h = null; return s;");
        EXPECT_EQ(r_ok.error, error_type::NoError);
        EXPECT_EQ(r_ok.value.to_string(), "hello");
    }

    // --- mcp::block layout invariants ---

    TEST(McpBlockTest, LayoutInvariants) {
        EXPECT_EQ(mcp::block::kHeadBytes, 64u);
        EXPECT_EQ(mcp::block::kBytes, static_cast<size_t>(config::kBlockMb) << 20);
        EXPECT_EQ(mcp::block::kPrint, mcp::block::kBytes / 8);
        EXPECT_EQ(mcp::block::kReply, mcp::block::kBytes - mcp::block::kPrint);
        EXPECT_EQ(mcp::block::kRingBytes, mcp::block::kPrint - mcp::block::kHeadBytes);
        EXPECT_LE(mcp::block::kWallOff + sizeof(uint32_t), mcp::block::kHeadBytes);
    }

} // namespace
