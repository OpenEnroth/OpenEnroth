#pragma once

#include <cassert>
#include <utility>
#include <memory>
#include <optional>
#include <unordered_map>
#include <string>
#include <string_view>

#include "Library/FileSystem/Interface/NormalPathView.h"

#include "Utility/String/TransparentFunctors.h"

namespace detail {

template<class T>
class FileSystemTrie;

template<class T>
class FileSystemTrieNode {
 public:
    FileSystemTrieNode(FileSystemTrieNode *parent, std::string_view key) : _parent(parent), _key(key) {}

    [[nodiscard]] bool hasValue() const {
        return _value.has_value();
    }

    [[nodiscard]] T &value() {
        return *_value;
    }

    [[nodiscard]] const T &value() const {
        return *_value;
    }

    [[nodiscard]] const auto &children() const {
        return _children;
    }

    [[nodiscard]] FileSystemTrieNode *child(std::string_view name) const {
        auto pos = _children.find(name);
        return pos == _children.end() ? nullptr : pos->second.get();
    }

    [[nodiscard]] FileSystemTrieNode *parent() const {
        return _parent;
    }

 private:
    friend class FileSystemTrie<T>;

 private:
    /** Parent of this node. */
    FileSystemTrieNode *_parent = nullptr;

    /** Key in the parent node. It's only used for node removal, and is not exposed through getters. */
    std::string _key;

    /** Value, if any. */
    std::optional<T> _value;

    /** Children map. It's possible to jump through hoops here and use `std::unordered_set` of 
     * `std::unique_ptr<FileSystemTrieNode>` since the key is stored in the `FileSystemTrieNode` anyway. 
     * But it's just not worth it. */
    std::unordered_map<TransparentString, std::unique_ptr<FileSystemTrieNode>, TransparentStringHash, TransparentStringEquals> _children;
};

/**
 * Trie map from an accessible `NormalPathView` to `T`. An empty path names `base`, or the root in the overloads that
 * take no `base`.
 * 
 * Each node can contain a value, even if it's not a leaf node. If the user needs a trie that only contains values in
 * the leaf nodes, then it's up to the user to maintain this invariant.
 * 
 * The only invariant maintained by `FileSystemTrie` is that it automatically drops all nodes that don't lie on a path 
 * to a value node. This means, for example, that the following code will leave the trie empty:
 * ```
 * FileSystemTrie<bool> trie;
 * trie.insertOrAssign(NormalPath("a/b/c"), true);
 * trie.erase(NormalPath("a/b"));
 * // trie is now empty, trie.find(NormalPath("a")) will return nullptr.
 * ```
 * 
 * Note that the interface of `FileSystemTrie` is a bit different from what one would expect a map-like class to offer.
 * We are directly exposing the fact that `FileSystemTrie` is a tree. For example, `erase` removes subtrees. A more
 * STL-like interface would expose something like `equal_range` to get a subtree, and a two-arg `erase` to drop it,
 * but that's just adding complexity where it's not warranted.
 */
template<class T>
class FileSystemTrie {
 public:
    using Node = FileSystemTrieNode<T>;

    FileSystemTrie() : _root(std::make_unique<Node>(nullptr, "")) {}

    Node *root() {
        return _root.get();
    }

    const Node *root() const {
        return const_cast<FileSystemTrie *>(this)->root();
    }

    Node *find(Node *base, NormalPathView relativePath) {
        assert(base && relativePath.isAccessible());

        for (std::string_view segment : relativePath.split()) {
            base = base->child(segment);
            if (!base)
                return base;
        }

        return base;
    }

    Node *find(NormalPathView path) {
        return find(root(), path);
    }

    const Node *find(const Node *base, NormalPathView relativePath) const {
        return const_cast<FileSystemTrie *>(this)->find(base, relativePath);
    }

    const Node *find(NormalPathView path) const {
        return const_cast<FileSystemTrie *>(this)->find(path);
    }

    /**
     * @param base                      Node to start at.
     * @param relativePath              Path to follow from `base`.
     * @param[out] tail                 The part of `relativePath` that's missing, empty if nothing is.
     * @return                          Deepest existing node on `relativePath`.
     */
    Node *walk(Node *base, NormalPathView relativePath, NormalPathView *tail = nullptr) {
        assert(base && relativePath.isAccessible());

        for (std::string_view segment : relativePath.split()) {
            if (Node *child = base->child(segment)) {
                base = child;
            } else {
                if (tail)
                    *tail = relativePath.tailAt(segment);
                return base;
            }
        }

        if (tail)
            *tail = {};
        return base;
    }

    Node *walk(NormalPathView path, NormalPathView *tail = nullptr) {
        return walk(root(), path, tail);
    }

    const Node *walk(const Node *base, NormalPathView relativePath, NormalPathView *tail = nullptr) const {
        return const_cast<FileSystemTrie *>(this)->walk(base, relativePath, tail);
    }

    const Node *walk(NormalPathView path, NormalPathView *tail = nullptr) const {
        return const_cast<FileSystemTrie *>(this)->walk(path, tail);
    }

    /**
     * @param base                      Node to start at.
     * @param relativePath              Path of the node to erase, relative to `base`.
     * @return                          Whether the node existed.
     */
    bool erase(Node *base, NormalPathView relativePath = {}) {
        assert(base);

        base = find(base, relativePath);
        if (!base)
            return false;

        base->_children.clear();
        base->_value = std::nullopt;
        _prune(base);
        return true;
    }

    bool erase(NormalPathView path) {
        return erase(root(), path);
    }

    /**
     * Drops everything below the node at `relativePath`, keeping its value.
     *
     * @param base                      Node to start at.
     * @param relativePath              Path of the node to chop, relative to `base`.
     */
    void chop(Node *base, NormalPathView relativePath = {}) {
        assert(base);

        base = find(base, relativePath);
        if (!base)
            return;

        base->_children.clear();
        _prune(base);
    }

    void chop(NormalPathView path) {
        chop(root(), path);
    }

    Node *insertOrAssign(Node *base, NormalPathView relativePath, T value) {
        assert(base);

        base = _grow(base, relativePath);
        base->_value = std::move(value);
        return base;
    }

    Node *insertOrAssign(NormalPathView path, T value) {
        return insertOrAssign(root(), path, std::move(value));
    }

    /**
     * @param base                      Node to insert under.
     * @param name                      Name of the child, a single segment.
     * @param value                     Value to store.
     * @return                          The child.
     */
    Node *insertOrAssignChild(Node *base, std::string_view name, T value) {
        assert(base && !name.empty() && !name.contains('/'));

        base = _growChild(base, name);
        base->_value = std::move(value);
        return base;
    }

    void clear() {
        erase(root());
    }

    bool isEmpty() const {
        return !root()->hasValue() && root()->children().empty();
    }

 private:
    Node *_prune(Node *node) {
        assert(node);
        while (node->children().empty() && !node->hasValue() && node != root()) {
            Node *parent = node->_parent;
            parent->_children.erase(node->_key); // node is destroyed here.
            node = parent;
        }
        return node;
    }

    Node *_grow(Node *base, NormalPathView relativePath) {
        assert(base && relativePath.isAccessible());

        for (std::string_view segment : relativePath.split())
            base = _growChild(base, segment);
        return base;
    }

    Node *_growChild(Node *base, std::string_view name) {
        if (Node *child = base->child(name))
            return child;
        return base->_children.emplace(name, std::make_unique<Node>(base, name)).first->second.get();
    }

 private:
    std::unique_ptr<FileSystemTrieNode<T>> _root;
};

} // namespace detail
