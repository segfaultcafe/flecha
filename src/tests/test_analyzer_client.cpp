#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

#include "lsp/analyzer_client.hpp"

namespace {

class AnalyzerClientTests : public ::testing::Test {
   protected:
    void SetUp() override {
        const auto* test =
            ::testing::UnitTest::GetInstance()->current_test_info();
        _root = std::filesystem::temp_directory_path() /
                (std::string("flecha_analyzer_client_") + test->name());
        std::filesystem::remove_all(_root);
        std::filesystem::create_directories(_root);
    }

    void TearDown() override { std::filesystem::remove_all(_root); }

    std::filesystem::path _root;
};

TEST_F(AnalyzerClientTests,
       RestartsAnalyzerAndReplaysLatestOpenDocumentsAfterCrash) {
    const std::filesystem::path source = _root / "main.fl";
    std::ofstream(source, std::ios::binary) << "module main;\nvoid main() {}\n";
    flecha::lsp::SubprocessAnalyzerClient client(FLECHA_ANALYZER_FIXTURE);
    EXPECT_EQ(client.Initialize(_root, std::nullopt), "analyzer-fixture");
    client.Open(source, "module main;\nvoid main() {}\n", 1);

    const std::string invalid =
        "module main;\n"
        "structure Holder { Missing resource; };\n"
        "&Missing borrow(&Holder holder) <-holder {\n"
        "    return &holder->resource;\n"
        "}\n";
    client.Change(source, invalid, 2);

    const flecha::lsp::AnalyzerSnapshot recovered = client.Diagnostics(source);
    ASSERT_EQ(recovered.version, 2);
    EXPECT_TRUE(
        std::ranges::any_of(recovered.diagnostics, [](const auto& diagnostic) {
            return diagnostic.message == "unknown type 'Missing'";
        }));

    const std::string valid =
        "module main;\n"
        "structure Resource { i32 value; };\n"
        "structure Holder { Resource resource; };\n"
        "&Resource borrow(&Holder holder) <-holder {\n"
        "    return &holder->resource;\n"
        "}\n";
    client.Change(source, valid, 3);

    const flecha::lsp::AnalyzerSnapshot refreshed = client.Diagnostics(source);
    ASSERT_EQ(refreshed.version, 3);
    EXPECT_TRUE(refreshed.diagnostics.empty());
    const auto tokens = client.SemanticTokens(source);
    EXPECT_FALSE(tokens.empty());
    EXPECT_TRUE(std::ranges::any_of(tokens, [](const auto& token) {
        return token.kind == "structureType";
    }));
    client.Shutdown();
}

TEST_F(AnalyzerClientTests,
       IdentifiesCallableValuesWithoutChangingSymbolKinds) {
    const auto source = _root / "main.fl";
    const std::string text = R"(module main;
func BytePredicate(u8) => (bool);
structure Filter { BytePredicate conditionFn; i32 count; };
bool positive(u8 value) { return value > 0; }
bool apply(BytePredicate conditionFn, u8 value) { return conditionFn(value); }
bool run(&Filter filter, u8 value) {
    BytePredicate typed = positive;
    predicate := [](u8 nextByte) => (bool) { return nextByte > 0; };
    bool result = typed(value) and predicate(value);
    BytePredicate captured = [own predicate](u8 nextByte) => (bool) {
        return predicate(nextByte);
    };
    return result and captured(value) and (filter->conditionFn)(value);
}
)";
    flecha::lsp::SubprocessAnalyzerClient client(FLECHA_ANALYZER_FIXTURE);
    client.Initialize(_root, std::nullopt);
    client.Open(source, text, 1);
    const auto snapshot = client.Diagnostics(source);
    for (const auto& diagnostic : snapshot.diagnostics)
        ADD_FAILURE() << diagnostic.message;
    ASSERT_TRUE(snapshot.diagnostics.empty());

    const auto tokens = client.SemanticTokens(source);
    const auto expectToken =
        [&](const std::string& snippet, std::size_t nameOffset,
            const std::string& kind, bool isCallable, bool isDeclaration) {
            const auto start = text.find(snippet);
            ASSERT_NE(start, std::string::npos) << snippet;
            const auto token = std::find_if(
                tokens.begin(), tokens.end(), [&](const auto& candidate) {
                    return candidate.range.startByte == start + nameOffset;
                });
            ASSERT_NE(token, tokens.end()) << snippet;
            EXPECT_EQ(token->kind, kind) << snippet;
            EXPECT_EQ(token->isCallable, isCallable) << snippet;
            EXPECT_EQ(token->isDeclaration, isDeclaration) << snippet;
        };
    expectToken("BytePredicate conditionFn;", 14, "field", true, true);
    expectToken("BytePredicate conditionFn,", 14, "parameter", true, true);
    expectToken("return conditionFn(value)", 7, "parameter", true, false);
    expectToken("->conditionFn)", 2, "field", true, false);
    expectToken("BytePredicate typed", 14, "localVariable", true, true);
    expectToken("typed(value)", 0, "localVariable", true, false);
    expectToken("predicate :=", 0, "localVariable", true, true);
    expectToken("predicate(value)", 0, "localVariable", true, false);
    expectToken("predicate(nextByte)", 0, "localVariable", true, false);
    expectToken("BytePredicate captured", 14, "localVariable", true, true);
    expectToken("captured(value)", 0, "localVariable", true, false);
    expectToken("func BytePredicate", 5, "callableType", false, true);
    expectToken("bool positive", 5, "function", false, true);
    expectToken("= positive", 2, "function", false, false);
    expectToken("u8 value)", 3, "parameter", false, true);
    expectToken("i32 count", 4, "field", false, true);
    expectToken("bool result", 5, "localVariable", false, true);

    const auto callOffset = text.find("return conditionFn(value)") + 7;
    const auto hover = client.Hover(source, callOffset);
    ASSERT_TRUE(hover);
    EXPECT_EQ(hover->kind, "parameter");
    const auto definition = client.Definition(source, callOffset);
    ASSERT_TRUE(definition);
    EXPECT_EQ(definition->startByte,
              text.find("BytePredicate conditionFn,") + 14);
    const auto rename = client.Rename(source, callOffset);
    ASSERT_TRUE(rename);
    EXPECT_EQ(rename->ranges.size(), 2u);
    client.Shutdown();
}

}  // namespace

TEST_F(AnalyzerClientTests, PreservesRelatedDecorationLocations) {
    const auto source = _root / "main.fl";
    flecha::lsp::SubprocessAnalyzerClient client(FLECHA_ANALYZER_FIXTURE);
    client.Initialize(_root, std::nullopt);
    client.Open(source,
                "module main; decoration meta { application(stringv name) "
                "target structure; }; @meta(42) structure Record {};",
                1);
    const auto snapshot = client.Diagnostics(source);
    const auto found =
        std::find_if(snapshot.diagnostics.begin(), snapshot.diagnostics.end(),
                     [](const auto& diagnostic) {
                         return diagnostic.code == "FLECHA-S0070";
                     });
    ASSERT_NE(found, snapshot.diagnostics.end());
    ASSERT_EQ(found->related.size(), 1u);
    EXPECT_EQ(found->related[0].file, source);
    EXPECT_EQ(found->related[0].message, "decoration contract declared here");
    EXPECT_LT(found->related[0].startByte, found->related[0].endByte);
}
