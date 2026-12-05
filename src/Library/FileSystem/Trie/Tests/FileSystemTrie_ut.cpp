#include <memory>
#include <utility>

#include "Testing/Unit/UnitTest.h"

#include "Library/FileSystem/Trie/FileSystemTrie.h"

UNIT_TEST(FileSystemTrie, AddRemove) {
    using namespace detail; // NOLINT

    FileSystemTrie<int> trie;

    trie.insertOrAssign("a/b/c", 10);
    trie.insertOrAssign("a/b/e/f/g", 20);
    EXPECT_TRUE(trie.erase("a/b/e/f"));
    EXPECT_FALSE(trie.erase("a/b/e/f"));

    EXPECT_NE(trie.find("a"), nullptr);
    EXPECT_FALSE(trie.find("a")->hasValue());

    EXPECT_NE(trie.find("a/b"), nullptr);
    EXPECT_FALSE(trie.find("a/b")->hasValue());

    EXPECT_NE(trie.find("a/b/c"), nullptr);
    EXPECT_TRUE(trie.find("a/b/c")->hasValue());
    EXPECT_EQ(trie.find("a/b/c")->value(), 10);

    EXPECT_EQ(trie.find("a/b/e"), nullptr);

    EXPECT_TRUE(trie.erase("a/b/c"));
    EXPECT_FALSE(trie.erase("a/b/c"));
    EXPECT_EQ(trie.find("a"), nullptr);
}

UNIT_TEST(FileSystemTrie, EmptyWalk) {
    using namespace detail; // NOLINT

    FileSystemTrie<bool> trie;
    PathView tail;
    FileSystemTrieNode<bool> *node = trie.walk("a/b/c", &tail);

    EXPECT_EQ(node, trie.root());
    EXPECT_EQ(tail, "a/b/c");
}

UNIT_TEST(FileSystemTrie, NonEmptyWalk) {
    using namespace detail; // NOLINT

    FileSystemTrie<int> trie;
    trie.insertOrAssign("a/b", 10);

    PathView tail;
    FileSystemTrieNode<int> *node = nullptr;

    node = trie.walk("a/b/c", &tail);
    EXPECT_EQ(node, trie.find("a/b"));
    EXPECT_EQ(tail, "c");

    node = trie.walk("a/b", &tail);
    EXPECT_EQ(node, trie.find("a/b"));
    EXPECT_EQ(tail, "");

    node = trie.walk("", &tail);
    EXPECT_EQ(node, trie.root());
    EXPECT_EQ(tail, "");
}

UNIT_TEST(FileSystemTrie, WalkClearsTail) {
    using namespace detail; // NOLINT

    FileSystemTrie<int> trie;
    trie.insertOrAssign("a/b", 10);

    PathView tail0 = "a/b";
    trie.walk("a/b", &tail0);
    EXPECT_EQ(tail0, "");

    PathView tail1 = "a/b";
    trie.walk("", &tail1);
    EXPECT_EQ(tail1, "");
}

