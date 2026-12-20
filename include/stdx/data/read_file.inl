#pragma once

using stdx::io::InputFileStream;
using stdx::io::IOException;
using stdx::io::OutputFileStream;
using stdx::io::OpenMode;
using stdx::io::Scanner;
using stdx::io::SeekingDirection;
using stdx::io::StreamOffset;
using stdx::io::StreamSize;

/**
 * @namespace stdx::data
 * @brief Structured-data formats (JSON, TOML, CSV) and the shared file reader.
 */
namespace stdx::data {
    /**
     * @internal
     * @brief Reads an entire file into a String.
     * @param path The file to read.
     * @return The file's contents.
     * @throws IOException if the file cannot be opened or a read fails.
     *
     * The one place the {@code parse(const Path&)} overloads of every data
     * format go through, so "parse this file" means the same thing — same
     * byte-for-byte read, same failure reported as an {@link IOException} naming
     * the path — whether the format is JSON, TOML, or CSV. The parse step that
     * follows throws the format's own {@code *ParseException}; the two error
     * kinds stay distinct (could-not-read vs. could-not-parse) so a caller can
     * tell a missing file from a malformed one.
     *
     * Read in binary so no newline translation alters the bytes; a text format's
     * own parser decides what a line ending means, not the C++ runtime.
     */
    [[nodiscard]]
    THROWS(IOException)
    inline String read_file(const Path& path) {
        InputFileStream stream(path, OpenMode::BINARY);
        if (!stream.is_open()) {
            throw IOException(Ops::fmt("could not open file: {}", path));
        }

        String contents;
        stream.seekg(0, SeekingDirection::ENDING);
        const StreamOffset size = stream.tellg();
        if (size > 0) {
            contents.resize(static_cast<usize>(size));
            stream.seekg(0, SeekingDirection::BEGINNING);
            stream.read(contents.data(), static_cast<StreamSize>(size));
        }

        // A read that set failbit/badbit without reaching eof is a genuine I/O
        // failure (a directory, a vanished file, a device error), distinct from
        // the clean short read that a normal end-of-file produces.
        if (stream.bad()) {
            throw IOException(Ops::fmt("error reading file: {}", path));
        }
        return contents;
    }

    /**
     * @internal
     * @brief Drains a {@link Scanner}'s remaining input into a String.
     * @param scanner The scanner to consume to exhaustion.
     * @return Its remaining content, lines rejoined with '\n'.
     * @throws IOException if the scanner's source fails mid-read.
     *
     * The shared drain behind every format's {@code parse(Scanner&)}. It reads
     * line by line to the end and rejoins with a single '\n', so the result is
     * the scanner's *textual* content rather than its raw bytes: a '\r\n' or a
     * lone '\r' terminator is normalized to '\n', and whatever delimiter the
     * scanner was set to is irrelevant (draining is by line, not token).
     *
     * That normalization is harmless for JSON and TOML, which are
     * whitespace-insensitive, and acceptable for CSV read as lines. A caller
     * that needs exact bytes - CSV with an embedded carriage return inside a
     * quoted field, say - should read the source itself and use
     * {@code parse(StringView)}. An {@code IO_ERROR} from the scanner is a source
     * failure and becomes an IOException; a clean end of input ends the drain.
     */
    [[nodiscard]]
    THROWS(IOException)
    inline String read_scanner(Scanner& scanner) {
        String contents;
        bool first = true;
        while (true) {
            Expected<String, Scanner::Error> line = scanner.next_line();
            if (line.has_value()) {
                if (!first) {
                    contents += '\n';
                }
                contents += *line;
                first = false;
                continue;
            }
            if (line.error() == Scanner::Error::IO_ERROR) {
                throw IOException("scanner source failed while reading");
            }
            break; // END_OF_INPUT
        }
        return contents;
    }

    /**
     * @internal
     * @brief Writes text to a file, replacing any previous contents atomically.
     * @param path The file to write.
     * @param contents The bytes to store, written unmodified.
     * @throws IOException if the file cannot be written or replaced.
     *
     * The shared write behind every format's {@code write_file}. The text goes
     * to a sibling "<path>.tmp" file, which is then renamed over @p path. If
     * anything fails, the temp file is removed and the original file is left
     * untouched, so a crash or full disk cannot leave a half-written document.
     *
     * Written in binary, for the same reason {@link read_file} reads binary.
     */
    THROWS(IOException)
    inline void write_file(const Path& path, StringView contents) {
        Path temp = path;
        temp += ".tmp";

        try {
            {
                OutputFileStream stream(temp, OpenMode::BINARY | OpenMode::TRUNCATE);
                if (!stream.is_open()) {
                    throw IOException(Ops::fmt("could not open file for writing: {}", temp));
                }
                stream.write(contents.data(), static_cast<StreamSize>(contents.size()));
                stream.close();
                if (stream.fail()) {
                    throw IOException(Ops::fmt("error writing file: {}", temp));
                }
            }

            ErrorCode ec;
            stdx::fs::rename(temp, path, ec);
            if (ec) {
                throw IOException(Ops::fmt("could not replace file {}: {}", path, ec.message()));
            }
        } catch (const Exception& _) {
            ErrorCode ignored;
            stdx::fs::remove(temp, ignored);
            throw;
        }
    }
}
