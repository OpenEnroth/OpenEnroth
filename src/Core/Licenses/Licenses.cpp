#include "Licenses.h"

#include <cstdlib>
#include <string>
#include <string_view>

#include "Library/FileSystem/Embedded/EmbeddedFileSystem.h"

#include "Utility/String/Format.h"

CMRC_DECLARE(licenses);

static std::string formatHeader(std::string_view title) {
    std::string line(80, '*');
    return fmt::format("{0}\n{1}\n{0}\n\n", line, title);
}

/**
 * @param fs                            File system with the license files, in one folder per library.
 * @param folder                        Path of the folder to format, printed as the header.
 * @return                              License texts in the folder, followed by the ones in its subfolders, which have
 *                                      headers of their own.
 */
static std::string formatLicenses(const FileSystem &fs, const std::string &folder) {
    std::string files;
    std::string folders;
    for (const DirectoryEntry &entry : fs.ls(folder)) {
        std::string path = folder + "/" + entry.name;
        if (entry.type == FILE_DIRECTORY) {
            folders += formatLicenses(fs, path);
        } else {
            std::string text(fs.read(path).str());
            std::erase(text, '\r'); // Some libraries commit license files with CRLF.
            files += fmt::format("==== {} ====\n\n{}\n\n", entry.name, text);
        }
    }
    return files.empty() ? folders : formatHeader(folder) + files + folders;
}

static std::string licenseTexts() {
    EmbeddedFileSystem fs(cmrc::licenses::get_filesystem(), "licenses");

    std::string result = formatLicenses(fs, "OpenEnroth");
    result += formatHeader("Third-party software");
    result += "OpenEnroth includes the third-party software below. To use a modified version of\n"
              "a library under the GNU LGPL, rebuild OpenEnroth against it from the source at\n"
              "https://github.com/OpenEnroth/OpenEnroth. The source of FFmpeg and OpenAL Soft\n"
              "is linked from https://github.com/OpenEnroth/OpenEnroth_Dependencies, and the\n"
              "source of libdwarf is at https://github.com/jeremy-rifkin/libdwarf-lite.\n\n";
    for (const DirectoryEntry &entry : fs.ls(""))
        if (entry.name != "OpenEnroth")
            result += formatLicenses(fs, entry.name);
    return result;
}

CLI::Option *addLicenseFlag(CliApp *app) {
    return app->add_flag_callback(
        "--license", [] {
            fmt::print("{}", licenseTexts());
            std::exit(EXIT_SUCCESS);
        },
        "Print licenses and exit.");
}
