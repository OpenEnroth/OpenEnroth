#include <string>

#include "Testing/Unit/UnitTest.h"
#include "Testing/Extensions/ScopedTestFolder.h"

#include "Engine/Benchmark/RunRecord.h"
#include "Library/FileSystem/Native/NativeFileSystem.h"

// Finder and Explorer metadata in the data folder changed the benchmark's game data hash.
UNIT_TEST(BenchmarkGameData, OsMetadataDoesNotChangeTheManifest) {
    ScopedTestFolder tmp("tmp_game_data_manifest");
    NativeFileSystem fs("tmp_game_data_manifest");
    fs.write("data/icons.lod", Blob());
    fs.write("data/Tables/Chest.txt", Blob());

    auto clean = bench::gameDataManifest(fs);
    ASSERT_EQ(clean.size(), 2u);
    std::string cleanSha = bench::gameDataSha256(clean);

    fs.write("data/.DS_Store", Blob());
    fs.write("data/Tables/.DS_Store", Blob());
    fs.write("data/.fseventsd/0000000000000001", Blob());
    fs.write("data/Thumbs.db", Blob());
    fs.write("data/desktop.ini", Blob());

    auto withMetadata = bench::gameDataManifest(fs);
    EXPECT_EQ(withMetadata.size(), 2u);
    EXPECT_EQ(bench::gameDataSha256(withMetadata), cleanSha);
}

UNIT_TEST(BenchmarkGameData, ManifestIsSortedByPathAndCountsOnlyFilesTheEngineOpens) {
    ScopedTestFolder tmp("tmp_game_data_sorted");
    NativeFileSystem fs("tmp_game_data_sorted");
    fs.write("data/Tables/Chest.txt", Blob());
    fs.write("data/bitmaps.lod", Blob());
    fs.write("data/resource_mask_table.json", Blob());
    fs.write("data/Thumbs.txt", Blob());

    auto manifest = bench::gameDataManifest(fs);
    ASSERT_EQ(manifest.size(), 3u);
    EXPECT_EQ(manifest[0].path, "data/Tables/Chest.txt");
    EXPECT_EQ(manifest[1].path, "data/bitmaps.lod");
    EXPECT_EQ(manifest[2].path, "data/resource_mask_table.json");
}

// The community patch's mouse cursors and ui.txt sit in the same folder and are never read.
UNIT_TEST(BenchmarkGameData, StrayFilesInTheFolderDoNotChangeTheManifest) {
    ScopedTestFolder tmp("tmp_game_data_stray");
    NativeFileSystem fs("tmp_game_data_stray");
    fs.write("data/icons.lod", Blob::copy("lod", 3));
    fs.write("data/Tables/Chest.txt", Blob());
    std::string cleanSha = bench::gameDataSha256(bench::gameDataManifest(fs));

    fs.write("data/ui.txt", Blob());
    fs.write("data/mousecursorshooter.bmp", Blob());
    fs.write("data/notes.txt", Blob());
    fs.write("data/mods/bitmaps.lod", Blob());

    auto withStray = bench::gameDataManifest(fs);
    EXPECT_EQ(withStray.size(), 2u);
    EXPECT_EQ(bench::gameDataSha256(withStray), cleanSha);
}

UNIT_TEST(BenchmarkGameData, ChangingAGameFileChangesTheManifest) {
    ScopedTestFolder tmp("tmp_game_data_changes");
    NativeFileSystem fs("tmp_game_data_changes");
    fs.write("data/icons.lod", Blob::copy("a", 1));
    fs.write("data/Tables/Chest.txt", Blob::copy("a", 1));
    std::string before = bench::gameDataSha256(bench::gameDataManifest(fs));

    fs.write("data/icons.lod", Blob::copy("b", 1));
    EXPECT_NE(bench::gameDataSha256(bench::gameDataManifest(fs)), before);
    fs.write("data/icons.lod", Blob::copy("a", 1));
    fs.write("data/Tables/Chest.txt", Blob::copy("b", 1));
    EXPECT_NE(bench::gameDataSha256(bench::gameDataManifest(fs)), before);
}
