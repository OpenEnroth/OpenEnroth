#!/usr/bin/env python3
"""Resolve a repo-relative path of a private dir to the private checkout or to the engine.

Rule (mm8-agents docs/two-repo-layout.md): a path whose first segment is a private dir resolves to
<private root>/<path> when that path exists there, else to <engine root>/<path>. A path that exists
on neither side is new, and lands beside its siblings: in the private checkout when its parent
directory exists there, else in the engine. Every other path resolves to the engine.
The engine root is $MM8_ENGINE_DIR when set, else the git toplevel of the current directory. It is
never derived from this file's location, because the tooling scripts move to the private checkout.
The private root of this engine checkout is $MM8_AGENTS_DIR, or the sibling ../mm8-agents when unset.
Any other engine root is a fixture tree, and its private root is its own sibling only.
A directory listing passes its exact directory (`docs/kb`, never `docs`): `docs/` exists on both sides.

Usage: from private_path import resolve. resolve("canon/x.png") returns an absolute path string.
       from private_path import ENGINE_ROOT, PRIVATE_ROOT (the two roots, resolved once at import).
"""
import os
import subprocess


def find_engine_root():
    if os.environ.get("MM8_ENGINE_DIR"):
        return os.path.abspath(os.environ["MM8_ENGINE_DIR"])
    top = subprocess.run(["git", "rev-parse", "--show-toplevel"], capture_output=True, text=True)
    if top.returncode != 0:
        raise RuntimeError("no engine root: set MM8_ENGINE_DIR or run from an engine checkout")
    return top.stdout.strip()


ENGINE_ROOT = find_engine_root()

PRIVATE_DIRS = frozenset({
    "docs", "quests", "canon", "scenarios", "masks", "routes", "regions", "invariants",
    "game-knowledge", "fork-renders", "checklists", "gametests",
})


def normalize(rel):
    if os.path.isabs(rel):
        raise ValueError(f"expected a repo-relative path, got {rel!r}")
    norm = os.path.normpath(rel).replace(os.sep, "/")
    if norm == ".." or norm.startswith("../"):
        raise ValueError(f"path escapes the repo: {rel!r}")
    return norm


def is_private(rel):
    rel = normalize(rel)
    return rel.split("/", 1)[0] in PRIVATE_DIRS


def private_root(engine_root=ENGINE_ROOT):
    if os.path.realpath(engine_root) == os.path.realpath(ENGINE_ROOT) and os.environ.get("MM8_AGENTS_DIR"):
        return os.environ["MM8_AGENTS_DIR"]
    return os.path.join(os.path.dirname(engine_root), "mm8-agents")


def resolve(rel, engine_root=ENGINE_ROOT):
    norm = normalize(rel)
    engine = os.path.join(engine_root, norm)
    if is_private(norm):
        private = os.path.join(private_root(engine_root), norm)
        if os.path.exists(private):
            return private
        if not os.path.exists(engine) and os.path.isdir(os.path.dirname(private)):
            return private
    return engine


PRIVATE_ROOT = private_root(ENGINE_ROOT)
