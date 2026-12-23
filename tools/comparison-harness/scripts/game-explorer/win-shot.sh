#!/usr/bin/env bash
# win-shot.sh - capture one window's pixels on macOS, without bringing it to the front.
#
# Usage: win-shot.sh <owner-substring> <out.png>
#
# Picks the largest on-screen window whose owner name contains <owner-substring> (case-insensitive),
# then runs `screencapture -x -o -l<window id>`. A window capture needs the Screen Recording
# permission for the terminal that runs this, but not an unlocked screen.
# The original MM8 under Whisky is owned by `wine64-preloader`, so oe-original.sh passes `wine64`.
set -euo pipefail

owner="${1:?usage: win-shot.sh <owner-substring> <out.png>}"
out="${2:?usage: win-shot.sh <owner-substring> <out.png>}"

id="$(swift - "$owner" <<'SW' 2>/dev/null
import CoreGraphics; import Foundation
let needle = CommandLine.arguments[1].lowercased()
let l = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as! [[String: Any]]
var best = 0.0, bestId = 0
for w in l {
  let o = ((w[kCGWindowOwnerName as String] as? String) ?? "").lowercased()
  if !o.contains(needle) { continue }
  guard let b = w[kCGWindowBounds as String] as? [String: Any] else { continue }
  let area = (b["Width"] as? Double ?? 0) * (b["Height"] as? Double ?? 0)
  if area > best { best = area; bestId = (w[kCGWindowNumber as String] as? Int) ?? 0 }
}
print(bestId)
SW
)"

if [ -z "$id" ] || [ "$id" = "0" ]; then
  echo "win-shot: no on-screen window owned by '$owner'" >&2
  exit 1
fi
rm -f "$out"
screencapture -x -o -l"$id" "$out"
[ -s "$out" ] || { echo "win-shot: screencapture wrote nothing for window $id (Screen Recording permission?)" >&2; exit 1; }
echo "$out"
