#include <version>

import stdx;

using stdx::data::csv::CsvDocument;
using stdx::data::csv::CsvParseException;
using stdx::data::json::Json;
using stdx::data::json::JsonParseException;
using stdx::data::toml::Toml;
using stdx::data::toml::TomlParseException;
using stdx::fs::Path;
using stdx::io::IOException;
using stdx::io::OutputFileStream;
using stdx::io::Scanner;

using namespace stdx::test;

namespace {
    [[nodiscard]]
    Path scratch_dir() {
        return stdx::fs::temp_directory_path() / "stdx_data_parse_file_test";
    }

    /// Writes @p text to a fresh file under the scratch dir and returns its path.
    [[nodiscard]]
    Path write_temp(StringView name, StringView text) {
        const Path dir = scratch_dir();
        stdx::fs::create_directories(dir);
        const Path path = dir / name;
        OutputFileStream out(path);
        out << text;
        out.close();
        return path;
    }
}

/**
 * @brief JSON parses from a Path, and reads the same value as from text.
 */
void test_json_from_path() {
    const Path path = write_temp("doc.json", R"({"name":"stdlibx","count":42})");

    const Json doc = Json::parse_file(path);
    expect_eq(doc.at("name").get<String>(), "stdlibx"s, "a JSON file parses by path");
    expect_eq(doc.at("count").get<i64>(), 42ll, "nested values survive the file round trip");

    const Optional<Json> maybe = Json::try_parse_file(path);
    expect(maybe.has_value(), "try_parse by path succeeds on a good file");
}

/**
 * @brief TOML parses from a Path.
 */
void test_toml_from_path() {
    const Path path = write_temp("config.toml", "title = \"demo\"\n[server]\nport = 8080\n");

    const Toml doc = Toml::parse_file(path);
    expect_eq(doc.at("title").get<String>(), "demo"s, "a TOML file parses by path");
    expect_eq(doc.at("server").at("port").get<i64>(), 8080ll, "a TOML table survives the file round trip");

    expect(Toml::try_parse_file(path).has_value(), "try_parse by path succeeds on a good file");
}

/**
 * @brief CSV parses from a Path, dialect argument carried through.
 */
void test_csv_from_path() {
    const Path path = write_temp("data.csv", "a,b,c\n1,2,3\n4,5,6\n");

    const CsvDocument doc = CsvDocument::parse_file(path);
    expect(doc.size() >= 1uz, "a CSV file parses by path and yields data rows");

    expect(CsvDocument::try_parse_file(path).has_value(), "try_parse by path succeeds on a good file");
}

/**
 * @brief A missing file is an IOException for parse, nullopt for try_parse.
 */
void test_missing_file() {
    const Path missing = scratch_dir() / "does_not_exist.json";
    stdx::fs::remove(missing); // ensure absent

    expect_throws<IOException>(
        [&] -> void { static_cast<void>(Json::parse_file(missing)); },
        "parse() of a missing file throws IOException, not a parse error"
    );

    expect(!Json::try_parse_file(missing).has_value(), "try_parse() of a missing file is nullopt"
    );
}

/**
 * @brief A present-but-malformed file is a parse exception, distinct from IOException.
 */
void test_malformed_file() {
    const Path bad_json = write_temp("bad.json", "{not valid json");
    expect_throws<JsonParseException>(
        [&] -> void { static_cast<void>(Json::parse_file(bad_json)); },
        "parse() of malformed JSON throws JsonParseException, not IOException"
    );
    expect(!Json::try_parse_file(bad_json).has_value(), "try_parse() of malformed JSON is nullopt");

    const Path bad_toml = write_temp("bad.toml", "key = = =");
    expect_throws<TomlParseException>(
        [&] -> void { static_cast<void>(Toml::parse_file(bad_toml)); },
        "parse() of malformed TOML throws TomlParseException"
    );
}

/**
 * @brief An empty file reads cleanly (empty content, not an IO error).
 */
void test_empty_file() {
    const Path empty = write_temp("empty.csv", "");
    // An empty document is valid CSV (no rows); the point is that reading an
    // empty file is not mistaken for an I/O failure.
    const Optional<CsvDocument> doc = CsvDocument::try_parse_file(empty);
    expect(doc.has_value(), "an empty file reads without an I/O error");
}

/**
 * @brief Each format parses from a Scanner, matching the StringView result.
 */
void test_parse_from_scanner() {
    {
        Scanner sc(R"({"name":"from-scanner","n":7})"s);
        const Json doc = Json::parse(sc);
        expect_eq(doc.at("name").get<String>(), "from-scanner"s, "JSON parses from a Scanner");
        expect_eq(doc.at("n").get<i64>(), 7ll, "JSON Scanner values are correct");
    }
    {
        // A multi-line document proves the line-drain rejoins correctly.
        Scanner sc("title = \"demo\"\n[server]\nport = 9090\n"s);
        const Toml doc = Toml::parse(sc);
        expect_eq(doc.at("title").get<String>(), "demo"s, "TOML parses from a Scanner");
        expect_eq(doc.at("server").at("port").get<i64>(), 9090ll, "multi-line TOML survives the drain");
    }
    {
        Scanner sc("a,b\n1,2\n3,4\n"s);
        const CsvDocument doc = CsvDocument::parse(sc);
        expect(doc.size() >= 1uz, "CSV parses from a Scanner");
    }
}

/**
 * @brief try_parse(Scanner&) reports malformed content as nullopt.
 */
void test_scanner_malformed() {
    Scanner sc("{ this is : not json"s);
    expect(!Json::try_parse(sc).has_value(), "try_parse of a malformed Scanner is nullopt");
}

int main(int argc, char* argv[]) {
    const int rc = run(argc, argv, {
        {"DataParseFile.json_from_path", test_json_from_path},
        {"DataParseFile.toml_from_path", test_toml_from_path},
        {"DataParseFile.csv_from_path", test_csv_from_path},
        {"DataParseFile.missing_file", test_missing_file},
        {"DataParseFile.malformed_file", test_malformed_file},
        {"DataParseFile.empty_file", test_empty_file},
        {"DataParseFile.parse_from_scanner", test_parse_from_scanner},
        {"DataParseFile.scanner_malformed", test_scanner_malformed},
    });
    stdx::fs::remove_all(scratch_dir());
    return rc;
}
