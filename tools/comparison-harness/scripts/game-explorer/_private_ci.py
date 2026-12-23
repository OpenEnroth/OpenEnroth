"""Put scripts/ci on sys.path and re-export the private_path names the tooling scripts import.

Import this file after putting its directory on sys.path. The scripts/ci location is fixed
relative to this file, and ENGINE_ROOT still comes from private_path (the engine checkout).
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "ci"))
from private_path import ENGINE_ROOT, PRIVATE_ROOT, private_root, resolve  # noqa: E402,F401
