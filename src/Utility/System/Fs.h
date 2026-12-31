#pragma once

#include <vector>

#include "Utility/Memory/Blob.h"
#include "Utility/System/FileStat.h"
#include "Utility/System/Path.h"

namespace fs {

/**
 * Checks whether `path` exists. Errors read as a missing path.
 *
 * @param path                          Path to check.
 * @return                              Whether `path` exists. `false` for an empty path.
 */
[[nodiscard]] bool exists(PathView path) noexcept;

/**
 * Looks up the type and size of `path`.
 *
 * @param path                          Path to stat.
 * @return                              Stats for `path`, or an empty `FileStat` on errors, for an empty path, or
 *                                      if `path` is neither a file nor a directory.
 */
[[nodiscard]] FileStat stat(PathView path) noexcept;

/**
 * Checks whether the owner of `path` isn't allowed to write it. Errors read as a missing path.
 *
 * @param path                          Path to check.
 * @return                              Whether `path` is write-protected. `false` for a missing or an empty path.
 */
[[nodiscard]] bool isWriteProtected(PathView path) noexcept;

/**
 * Splits `path` into its longest existing prefix and the rest. Prefixes are checked one segment at a time, so a file
 * in the middle of `path` ends the prefix, and `"games.lod/d.odm"` splits into `"games.lod"` and `"d.odm"`. Errors
 * read as a missing path.
 *
 * Trailing separators are not checked, so `"games.lod/"` gives `"games.lod"` with an empty tail.
 *
 * @param path                          Path to walk.
 * @param[out] tail                     If not null, receives the part of `path` that doesn't exist, starting at its
 *                                      first segment. Empty if all of `path` exists.
 * @return                              The existing prefix of `path`, without trailing separators. A root is taken
 *                                      to exist without a check, so `"/nope"` gives `"/"`. Empty if not even the
 *                                      first segment exists. Non-empty results point into the string that `path`
 *                                      views.
 */
[[nodiscard]] PathView walk(PathView path, PathView *tail = nullptr) noexcept;

/**
 * Lists a directory. Entries that can't be stat'ed are skipped, and a directory that can't be opened lists as empty,
 * so the result is always in sync with what `stat` returns.
 *
 * @param path                          Path to a directory to list.
 * @return                              Directory entries, in unspecified order. Names are WTF-8 on Windows, byte
 *                                      strings on POSIX.
 * @throws Exception                    If `path` isn't a directory, e.g. if it is empty, doesn't exist, or is a
 *                                      file.
 */
[[nodiscard]] std::vector<DirectoryEntry> ls(PathView path);

/**
 * Same as `ls` above, but appends into a vector the caller already has, saving an allocation.
 *
 * @param path                          Path to a directory to list.
 * @param[out] entries                  Vector to append the entries to.
 * @throws Exception                    Same as the overload above.
 */
void ls(PathView path, std::vector<DirectoryEntry> *entries);

/**
 * Memory-maps the file at `path`, unless it's empty. The blob reads the file as it is on disk: changes to the file show
 * up in it, and if the file gets truncated, reading past the new end crashes the process on Linux and macOS. Windows
 * doesn't let a mapped file be truncated, so writing it while the blob is alive throws there.
 *
 * @param path                          Path to a file.
 * @return                              Contents of the file, with its absolute path as the display path.
 * @throws Exception                    If the file can't be read, and for an empty path.
 */
[[nodiscard]] Blob read(PathView path);

/**
 * Writes the file at `path`, replacing what was there. Missing parent directories are created.
 *
 * @param path                          Path to a file.
 * @param data                          Data to write. Must not be a mapping of the file at `path`. Opening the file
 *                                      for writing truncates it, and on Windows fails while a mapping of it is open.
 * @throws Exception                    On errors, and for an empty path.
 */
void write(PathView path, const Blob &data);

/**
 * Renames the file or directory at `srcPath`, like the OS does it. A file that's already at `dstPath` is replaced in
 * one step, so if this fails, it's still there. On POSIX a write-protected file is replaced too, and a directory can
 * replace an empty one. On Windows a file can also be renamed to another drive, but then it's copied, and that takes
 * more than one step.
 *
 * @param srcPath                       Path to rename.
 * @param dstPath                       New path. Its parent directory has to exist.
 * @throws Exception                    On errors, and for an empty path.
 */
void rename(PathView srcPath, PathView dstPath);

/**
 * Removes the file or directory at `path`. A directory is removed with everything that's in it.
 *
 * @param path                          Path to remove.
 * @return                              Whether anything was removed. `false` for an empty path.
 * @throws Exception                    On errors, e.g. missing permissions.
 */
bool remove(PathView path);

/**
 * Creates the directory at `path`, along with all missing parents. Does nothing if it already exists.
 *
 * @param path                          Path to the directory to create.
 * @throws Exception                    On errors, and for an empty path.
 */
void mkdirs(PathView path);

/**
 * @return                              Current working directory.
 * @throws Exception                    On errors.
 */
[[nodiscard]] Path cwd();

/**
 * @return                              Directory for temporary files.
 * @throws Exception                    On errors.
 */
[[nodiscard]] Path tmp();

/**
 * Resolves `path` against the current directory.
 *
 * On Windows this isn't lexical. A drive-relative `"C:x"` resolves against the current directory of drive C, which
 * only the OS knows.
 *
 * @param path                          Path to resolve.
 * @return                              Absolute copy of `path`.
 * @throws Exception                    On errors, and for an empty path.
 */
[[nodiscard]] Path absolute(PathView path);

} // namespace fs
