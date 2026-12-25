module;
#include <filesystem>
#include <string>
export module junopl.sourceprovider.error;

export namespace JunoPL {
enum class SourceErrorCode {
    NotFound,
    NotReadable,
    NotDirectory,
    NotWritable
};

struct SourceError {
    SourceErrorCode code;
    std::filesystem::path path;
    std::string osMessage; // human-readable OS error (from errno), may be empty

    std::string message() const {
        switch (code) {
        case SourceErrorCode::NotFound:
            return std::string("no such file or directory: '") + path.string() +
                   "'";
        case SourceErrorCode::NotReadable:
            return std::string("cannot read file: '") + path.string() + "'";
        case SourceErrorCode::NotDirectory:
            return std::string("not a directory: '") + path.string() + "'";
        case SourceErrorCode::NotWritable:
            return std::string("cannot write to file: '") + path.string() +
                   "'";
        }
        return std::string("source error: '") + path.string() + "'";
    }
};
}