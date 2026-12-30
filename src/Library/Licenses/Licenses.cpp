#include "Licenses.h"

#include <string>
#include <string_view>

#include "Library/FileSystem/Embedded/EmbeddedFileSystem.h"

#include "Utility/String/Format.h"

CMRC_DECLARE(openenroth);

static std::string formatHeader(std::string_view title) {
    return fmt::format("{0:*<80}\n{1}\n{0:*<80}\n\n", "", title);
}

/**
 * @param fs                            File system with the license files, in one folder per library.
 * @param library                       Path of a folder in `licenses`, printed as the name of the library.
 * @return                              License texts in the folder, followed by the ones in its subfolders.
 */
static std::string formatLicenses(const FileSystem &fs, const std::string &library) {
    std::string files;
    std::string folders;
    for (const DirectoryEntry &entry : fs.ls("licenses/" + library)) {
        std::string path = library + "/" + entry.name;
        if (entry.type == FILE_DIRECTORY) {
            folders += formatLicenses(fs, path);
        } else {
            std::string text(fs.read("licenses/" + path).str());
            std::erase(text, '\r'); // Some libraries commit license files with CRLF.
            text.erase(0, text.find_first_not_of('\n'));
            text.erase(text.find_last_not_of('\n') + 1);
            files += fmt::format("==== {} ====\n\n{}\n\n", entry.name, text);
        }
    }
    return files.empty() ? folders : formatHeader(library) + files + folders;
}

std::string licenseTexts() {
    EmbeddedFileSystem fs(cmrc::openenroth::get_filesystem(), "embedded");

    std::string result = formatLicenses(fs, "OpenEnroth");
    result += formatHeader("Third-party software");
    result += "OpenEnroth includes the third-party software below. To use a modified version of\n"
              "a library under the GNU LGPL, rebuild OpenEnroth against it from the source at\n"
              "https://github.com/OpenEnroth/OpenEnroth. The source of the libraries is linked\n"
              "from there, or from https://github.com/OpenEnroth/OpenEnroth_Dependencies.\n\n";
    for (const DirectoryEntry &entry : fs.ls("licenses"))
        if (entry.name != "OpenEnroth")
            result += formatLicenses(fs, entry.name);
    return result;
}
