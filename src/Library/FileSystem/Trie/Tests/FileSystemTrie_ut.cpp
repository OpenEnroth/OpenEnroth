#include <memory>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/FileSystem/Trie/FileSystemTrie.h"

UNIT_TEST(FileSystemTrie, AddRemove) {
    using namespace detail; // NOLINT

    FileSystemTrie<int> trie;

    trie.insertOrAssign(NormalPath("a/b/c"), 10);
    trie.insertOrAssign(NormalPath("a/b/e/f/g"), 20);
    EXPECT_TRUE(trie.erase(NormalPath("a/b/e/f")));
    EXPECT_FALSE(trie.erase(NormalPath("a/b/e/f")));

    EXPECT_NE(trie.find(NormalPath("a")), nullptr);
    EXPECT_FALSE(trie.find(NormalPath("a"))->hasValue());

    EXPECT_NE(trie.find(NormalPath("a/b")), nullptr);
    EXPECT_FALSE(trie.find(NormalPath("a/b"))->hasValue());

    EXPECT_NE(trie.find(NormalPath("a/b/c")), nullptr);
    EXPECT_TRUE(trie.find(NormalPath("a/b/c"))->hasValue());
    EXPECT_EQ(trie.find(NormalPath("a/b/c"))->value(), 10);

    EXPECT_EQ(trie.find(NormalPath("a/b/e")), nullptr);

    EXPECT_TRUE(trie.erase(NormalPath("a/b/c")));
    EXPECT_FALSE(trie.erase(NormalPath("a/b/c")));
    EXPECT_EQ(trie.find(NormalPath("a")), nullptr);
}

UNIT_TEST(FileSystemTrie, EmptyWalk) {
    using namespace detail; // NOLINT

    FileSystemTrie<bool> trie;
    NormalPath path("a/b/c");
    NormalPathView tail;
    FileSystemTrieNode<bool> *node = trie.walk(path, &tail);

    EXPECT_EQ(node, trie.root());
    EXPECT_EQ(tail.str(), "a/b/c");
}

UNIT_TEST(FileSystemTrie, NonEmptyWalk) {
    using namespace detail; // NOLINT

    FileSystemTrie<int> trie;
    trie.insertOrAssign(NormalPath("a/b"), 10);

    NormalPathView tail;
    FileSystemTrieNode<int> *node = nullptr;

    NormalPath path0("a/b/c");
    node = trie.walk(path0, &tail);
    EXPECT_EQ(node, trie.find(NormalPath("a/b")));
    EXPECT_EQ(tail.str(), "c");

    NormalPath path1("a/b");
    node = trie.walk(path1, &tail);
    EXPECT_EQ(node, trie.find(NormalPath("a/b")));
    EXPECT_TRUE(tail.isEmpty());

    node = trie.walk(NormalPath(), &tail);
    EXPECT_EQ(node, trie.root());
    EXPECT_TRUE(tail.isEmpty());
}

UNIT_TEST(FileSystemTrie, WalkClearsTail) {
    using namespace detail; // NOLINT

    FileSystemTrie<int> trie;
    trie.insertOrAssign(NormalPath("a/b"), 10);

    NormalPath path("a/b");
    NormalPathView tail0 = path;
    trie.walk(path, &tail0);
    EXPECT_TRUE(tail0.isEmpty());

    NormalPathView tail1 = path;
    trie.walk(NormalPath(), &tail1);
    EXPECT_TRUE(tail1.isEmpty());
}

