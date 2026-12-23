#!/usr/bin/env bash
# oe-original.sh — mechanical driver for the ORIGINAL MM8 running under Whisky.
#
# Self-contained: window capture is win-shot.sh beside this script, input is inline swift/osascript,
# and the recipe is project notes §6. No tool outside the repo is called.
# A fenced seat reaches this through the broker client's `lane oe-original <action> <value> ...`
# save-restore-slot run from a non-fenced seat only.
#
# Usage:
#   oe-original.sh launch                    # wine hygiene + launch mm8.exe, wait for window
#   oe-original.sh shot [out.png]             # window-targeted screenshot, asserts non-black
#   oe-original.sh click <rx> <ry>            # click in 640x480 render coords
#   oe-original.sh key <string>               # send a keystroke (or return/escape/tab)
#   oe-original.sh key-hold <UP|DOWN|LEFT|RIGHT|code:N> <secs>  # hold a key for real wall-clock time (movement)
#   oe-original.sh health                     # report wine procs / window / lock / capture-probe
#   oe-original.sh capture-probe              # standalone: can this session capture pixels at all?
#                                              # (probes a window that's ALWAYS present —
#                                              # Dock's desktop-layer window — independent of MM8/wine
#                                              # even being up, so a bare-launchd lineage with no
#                                              # Screen Recording TCC fails loud here instead of the
#                                              # old health check silently reporting OK when there was
#                                              # simply no MM8 window yet to try capturing)
#   oe-original.sh save-list                  # list save files in the live Saves/ dir
#   oe-original.sh save-backup <slot> <name>  # copy Saves/<slot>.dod -> repo project data<name>.dod
#   oe-original.sh save-restore <name>        # copy repo project data<name>.dod (else project data) -> Saves/<name>.dod
#   oe-original.sh save-restore-slot <name> <NNN>  # same source -> Saves/saveNNN.dod
#                                              # (the Load Game menu only lists real
#                                              # save%03d.dod-named slots, see episode 6's own
#                                              # finding — save-restore alone is not enough for a
#                                              # scenario's `precondition: { save: ... }` to be
#                                              # visible in the in-game Load Game list)
#   oe-original.sh cleanup                    # kill wine procs, verify 0 left (VM mode: stop the VM)
#   oe-original.sh vm-put <host-file> <saves-name>   # VM mode only: any host file -> VM Saves/<saves-name>
#   oe-original.sh vm-get <saves-name> <host-file>   # VM mode only: VM Saves/<saves-name> -> host file
#   oe-original.sh vm-sh <snippet>            # VM mode only: a bash snippet in the VM with DISPLAY and WINEPREFIX set
#   oe-original.sh key xkey:<X keysym>        # VM mode only: a named key, e.g. xkey:F11
#   oe-original.sh capture <save-name> [slot] # VM mode only: one job - start VM, load project data<name>.dod through
#                                              # the menus, write capture/out/original-<name>.png, stop VM
#
# VM mode: when ~/mm8orig/mm8orig.yaml exists (or OE_ORIGINAL_MODE=vm) every subcommand drives
# the original inside the lima VM mm8orig (Xvfb + wine + xdotool) instead of Whisky. See project tooling
#
# Env overrides (defaults match the proven runbook recipe):
#   OE_ORIGINAL_WINE, OE_ORIGINAL_PREFIX, OE_ORIGINAL_GD
set -euo pipefail

PRIV="${MM8_AGENTS_DIR:?MM8_AGENTS_DIR is unset, so the private checkout is not here}"
TOOLS="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"  # win-shot.sh lives beside this script

WINE="${OE_ORIGINAL_WINE:-$HOME/Library/Application Support/com.isaacmarovitz.Whisky/Libraries/Wine/bin/wine64}"
export WINEPREFIX="${OE_ORIGINAL_PREFIX:-$HOME/Library/Containers/com.isaacmarovitz.Whisky/Bottles/DB5B5739-BFE0-435E-9468-B3AD615104FA}"
GD="${OE_ORIGINAL_GD:-$HOME/repos/mm8_analysis/Games/MM8/Might and Magic 8}"

# a wine process exec'd directly from this ssh lane's own shell never gets a
# WindowServer/Aqua session — winemac.drv's DllMain PROCESS_ATTACH fails, wine falls back to
# "nodrv", and CreateWindow returns nothing usable. Well-behaved exes (MM8Setup.Exe, MM8-Rel.exe)
# silently exit; mm8.exe doesn't null-check the result and crashes with EAccessViolation at a
# fixed address in its own window-creation callback. Reproduced with a stock notepad.exe AND a
# brand-new throwaway WINEPREFIX (rules out MM8/bottle-specific corruption) — see
# project notes Fix: bootstrap wine as a one-shot
# LaunchAgent-style job in the GUI launchd domain (gui/<uid>) instead of a bare `nohup ... &` from
# the ssh shell — that domain IS bridged to the console user's Aqua/WindowServer session, and no
# root/sudo is needed to submit into your OWN uid's gui/ domain. Verified live: mm8.exe launched
# this way renders the real 640x508 main menu with zero crashes (ErrorLog.txt's crash counter
# stayed flat across the run). NOTE: this does NOT fix `click`/`key`/`key-hold` below — CGEventPost
# is silently dropped regardless of launch domain, a separate TCC/Accessibility grant gap on this
# lane's identity (confirmed: routing the click's own swift invocation through the same gui/<uid>
# bootstrap made no difference). That remains a founder-side-only fix.
LAUNCHD_LABEL="com.oe.mm8original"
GUI_DOMAIN="gui/$(id -u)"

# Documented exact path (AC: "задокументировать точный путь") — the original's own save
# directory, holding *.dod files (autosave.dod always present; save slots created by the
# in-game Save menu). NOT the same tree as the repo's committed project data corpus below.
SAVES_LIVE="$GD/Saves"
SAVES_CORPUS="$PRIV/saves"

# win-shot.sh matches on owner-name substring, not window title; the live MM8 window's
# owner is `wine64-preloader`, never `mm8` (runbook §6, "Direct launch that actually works").
WIN_OWNER="wine64"

err() { echo "ERROR: $*" >&2; exit 1; }

# --- process hygiene (runbook §6: -x EXACT match only, never -f — substring pkill on this
# host can hit an unrelated agent process whose argv happens to mention these names) ---
wine_hygiene() {
  launchctl bootout "$GUI_DOMAIN/$LAUNCHD_LABEL" 2>/dev/null || true
  pkill -9 -x wine64-preloader 2>/dev/null || true
  pkill -9 -x wineserver 2>/dev/null || true
  pkill -9 -x mm8.exe 2>/dev/null || true
  sleep 1
}

wine_proc_count() {
  {
    pgrep -x wine64-preloader 2>/dev/null || true
    pgrep -x wineserver 2>/dev/null || true
    pgrep -x mm8.exe 2>/dev/null || true
  } | wc -l | tr -d ' '
}

screen_locked() {
  swift - <<'SW' 2>/dev/null
import CoreGraphics; import Foundation
if let d = CGSessionCopyCurrentDictionary() as? [String: Any] {
  print((d["CGSSessionScreenIsLocked"] as? Int) ?? 0)
} else {
  print(0)
}
SW
}

# Prints "WX WY WW WH" for the live MM8 window, or "NONE".
window_geometry() {
  swift - "$WIN_OWNER" <<'SW' 2>/dev/null
import CoreGraphics; import Foundation
let needle = CommandLine.arguments[1].lowercased()
let l = CGWindowListCopyWindowInfo([.optionOnScreenOnly], kCGNullWindowID) as! [[String: Any]]
var best = 0.0, bx = 0.0, by = 0.0, bw = 0.0, bh = 0.0
for w in l {
  let o = ((w[kCGWindowOwnerName as String] as? String) ?? "").lowercased()
  if !o.contains(needle) { continue }
  guard let b = w[kCGWindowBounds as String] as? [String: Any] else { continue }
  let ww = b["Width"] as? Double ?? 0, hh = b["Height"] as? Double ?? 0
  if ww * hh > best { best = ww * hh; bx = b["X"] as? Double ?? 0; by = b["Y"] as? Double ?? 0; bw = ww; bh = hh }
}
if best == 0 { print("NONE") } else { print("\(Int(bx)) \(Int(by)) \(Int(bw)) \(Int(bh))") }
SW
}

assert_non_black() {
  # the lane's bare python3 can lack Pillow: use the CI venv when it has it
  local py=python3 venv="${MM8_CI_PYTHON_VENV:-$HOME/.cache/openenroth-mm8-ci-python-venv}/bin/python3"
  python3 -c 'import PIL, numpy' 2>/dev/null || { [ -x "$venv" ] && py="$venv"; true; }
  "$py" - "$1" <<'PY'
import sys
from PIL import Image
import numpy as np
img = np.asarray(Image.open(sys.argv[1]).convert("RGB"), dtype=np.int32)
std = float(img.std())
if std < 2.0:
    print(f"BLACK_OR_FLAT std={std:.3f}")
    sys.exit(1)
print(f"non-black: std={std:.2f} mean={img.mean():.2f}")
PY
}

# "Dock" owns a full-screen desktop-layer window that is on-screen at all times macOS is
# running, whether or not MM8/wine is up and whether or not any Finder window is open — makes
# this probe independent of game/window state, unlike the MM8-window-conditional check below.
PROBE_WINDOW_OWNER="Dock"

# Returns 0 if this session can actually capture pixels via the same screencapture -l<id> path
# win-shot.sh/oe-original.sh shot use, 1 otherwise (no window found, screencapture itself
# failed/produced no file, or the result is black/flat — e.g. no Screen Recording TCC grant).
capture_probe() {
  local out=/tmp/oe-original-capture-probe.png
  rm -f "$out"
  "$TOOLS/win-shot.sh" "$PROBE_WINDOW_OWNER" "$out" >/tmp/oe-original-capture-probe.log 2>&1 || return 1
  [ -s "$out" ] || return 1
  assert_non_black "$out" >/tmp/oe-original-capture-probe.log 2>&1
}

cmd_launch() {
  wine_hygiene
  [ -d "$GD" ] || err "game directory not found: $GD"
  local log=/tmp/oe-original-mm8.log
  local plist=/tmp/${LAUNCHD_LABEL}.plist
  rm -f "$log"
  # must submit into the gui/<uid> launchd domain (Aqua/WindowServer-bridged), not
  # exec wine directly from this shell — see the note above WINE/WINEPREFIX/GD for why.
  cat >"$plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>Label</key><string>$LAUNCHD_LABEL</string>
  <key>ProgramArguments</key>
  <array>
    <string>$WINE</string>
    <string>mm8.exe</string>
  </array>
  <key>WorkingDirectory</key><string>$GD</string>
  <key>EnvironmentVariables</key>
  <dict>
    <key>WINEPREFIX</key><string>$WINEPREFIX</string>
    <key>WINEDEBUG</key><string>-all</string>
  </dict>
  <key>StandardOutPath</key><string>$log</string>
  <key>StandardErrorPath</key><string>$log</string>
  <key>RunAtLoad</key><true/>
</dict>
</plist>
PLIST
  launchctl bootstrap "$GUI_DOMAIN" "$plist" || err "launchctl bootstrap failed — check $log"
  echo "launching mm8.exe under Whisky via $GUI_DOMAIN, waiting for window (owner~$WIN_OWNER)..."
  local geo="NONE" waited=0
  while [ "$waited" -lt 30 ]; do
    geo="$(window_geometry)"
    [ "$geo" != "NONE" ] && break
    sleep 1
    waited=$((waited + 1))
  done
  [ "$geo" != "NONE" ] || err "window did not appear within 30s — check $log"
  echo "window found after ${waited}s: geometry(x y w h)=$geo"
  echo "note: main menu itself becomes interactive ~20s after this (NoIntro-patched mm8.ini) — the driver does not need to wait further, but an immediate 'shot'/'click' may still land mid-boot."
}

cmd_shot() {
  local out="${1:-/tmp/oe-original-shot.png}"
  "$TOOLS/win-shot.sh" "$WIN_OWNER" "$out" >/dev/null
  assert_non_black "$out"
  echo "$out"
}

cmd_click() {
  local rx="${1:?usage: click <rx> <ry>}" ry="${2:?usage: click <rx> <ry>}"
  local geo; geo="$(window_geometry)"
  [ "$geo" != "NONE" ] || err "no live MM8 window found (owner~$WIN_OWNER) — run 'launch' first"
  read -r wx wy _ wh <<<"$geo"
  local chrome=$((wh - 480))
  local sx=$((wx + rx)) sy=$((wy + chrome + ry))
  swift - "click" "$sx" "$sy" <<'SW'
import CoreGraphics; import Foundation
let a = CommandLine.arguments
let pt = CGPoint(x: Double(a[2])!, y: Double(a[3])!)
let src = CGEventSource(stateID: .hidSystemState)
CGWarpMouseCursorPosition(pt)
CGEvent(mouseEventSource: src, mouseType: .mouseMoved, mouseCursorPosition: pt, mouseButton: .left)?.post(tap: .cghidEventTap)
usleep(80000)
CGEvent(mouseEventSource: src, mouseType: .leftMouseDown, mouseCursorPosition: pt, mouseButton: .left)?.post(tap: .cghidEventTap)
usleep(80000)
CGEvent(mouseEventSource: src, mouseType: .leftMouseUp, mouseCursorPosition: pt, mouseButton: .left)?.post(tap: .cghidEventTap)
print("click at screen \(Int(pt.x)),\(Int(pt.y)) (render \(a[1]))")
SW
}

# Prints the wine64-preloader pid. err exits only the $(...) subshell, so callers check the status.
focus_wine() {
  local pid; pid="$(pgrep -x wine64-preloader | head -1 || true)"
  [ -n "$pid" ] || err "no live wine64-preloader process — run 'launch' first"
  osascript - "$pid" <<'OSA' >/dev/null || err "could not bring wine64-preloader pid $pid to the front"
on run argv
  set targetPid to (item 1 of argv) as integer
  tell application "System Events"
    set frontmost of (first application process whose unix id is targetPid) to true
  end tell
end run
OSA
  sleep 0.2
  echo "$pid"
}

cmd_key() {
  local keystr="${1:?usage: key <string>}"
  local pid; pid="$(focus_wine)" || exit 1
  case "$keystr" in
    return|enter) osascript -e 'tell application "System Events" to key code 36' ;;
    escape|esc)   osascript -e 'tell application "System Events" to key code 53' ;;
    tab)          osascript -e 'tell application "System Events" to key code 48' ;;
    *)            osascript - "$keystr" <<'OSA'
on run argv
  tell application "System Events" to keystroke (item 1 of argv)
end run
OSA
    ;;
  esac
  echo "sent key '$keystr' to wine64-preloader (pid $pid)"
}

cmd_key_hold() {
  local keystr="${1:?usage: key-hold <UP|DOWN|LEFT|RIGHT|code:N> <seconds>}" secs="${2:?usage: key-hold <UP|DOWN|LEFT|RIGHT|code:N> <seconds>}"
  local pid; pid="$(focus_wine)" || exit 1
  local code
  case "$keystr" in
    UP) code=126 ;;
    DOWN) code=125 ;;
    LEFT) code=123 ;;
    RIGHT) code=124 ;;
    code:*) code="${keystr#code:}" ;;
    *) err "unknown key-hold key '$keystr' (want UP|DOWN|LEFT|RIGHT|code:N)" ;;
  esac
  swift - "$code" "$secs" <<'SW'
import CoreGraphics; import Foundation
let a = CommandLine.arguments
let code = CGKeyCode(a[1])!
let secs = Double(a[2])!
let src = CGEventSource(stateID: .hidSystemState)
CGEvent(keyboardEventSource: src, virtualKey: code, keyDown: true)?.post(tap: .cghidEventTap)
Thread.sleep(forTimeInterval: secs)
CGEvent(keyboardEventSource: src, virtualKey: code, keyDown: false)?.post(tap: .cghidEventTap)
SW
  echo "held key code $code for ${secs}s (wine64-preloader pid $pid)"
}

cmd_capture_probe() {
  if capture_probe; then
    echo "capture-probe: OK (session can capture pixels via screencapture -l<id>, owner~$PROBE_WINDOW_OWNER)"
  else
    err "capture-probe: session cannot capture (no Screen Recording TCC on this lineage) — run on the host-terminal lane. Details: $(cat /tmp/oe-original-capture-probe.log 2>/dev/null)"
  fi
}

cmd_health() {
  local ok=1
  local nproc; nproc="$(wine_proc_count)"
  echo "wine processes: $nproc"

  local locked; locked="$(screen_locked)"
  echo "screen locked: $locked"
  if [ "$locked" != "0" ]; then
    echo "FAIL: screen is locked (CGSSessionScreenIsLocked=$locked) — nothing is capturable"
    ok=0
  fi

  # probe capture capability independently of whether an MM8 window exists yet — the
  # MM8-window-conditional check further below stayed silent (and health reported OK) in the
  # exact failure case this exists for: 0 wine processes, screen unlocked, no window to try.
  if [ "$locked" = "0" ]; then
    if capture_probe; then
      echo "capture-probe: OK (session can capture pixels via screencapture -l<id>, owner~$PROBE_WINDOW_OWNER)"
    else
      echo "FAIL: capture-probe failed — session cannot capture (no Screen Recording TCC on this lineage) — run on the host-terminal lane"
      ok=0
    fi
  fi

  local geo; geo="$(window_geometry)"
  if [ "$geo" = "NONE" ]; then
    echo "MM8 window: not found (owner~$WIN_OWNER) — game not running or not yet visible"
  else
    echo "MM8 window: found, geometry(x y w h)=$geo"
    if [ "$locked" = "0" ]; then
      local shot=/tmp/oe-original-health.png
      if "$TOOLS/win-shot.sh" "$WIN_OWNER" "$shot" >/dev/null 2>&1 && assert_non_black "$shot"; then
        echo "capture: non-black ($shot)"
      else
        echo "FAIL: capture came back black/flat or failed"
        ok=0
      fi
    fi
  fi

  if [ "$ok" -eq 1 ]; then
    echo "health: OK"
  else
    err "health: FAILED (see above)"
  fi
}

# project data<name>.dod wins over the original-loadable copy of the same name.
corpus_save_path() {
  local name="$1"
  if [ -f "$SAVES_CORPUS/$name.dod" ]; then echo "$SAVES_CORPUS/$name.dod"; else echo "$SAVES_CORPUS/original-loadable/$name.dod"; fi
}

cmd_save_list() {
  [ -d "$SAVES_LIVE" ] || err "live Saves/ dir not found: $SAVES_LIVE"
  ls -la "$SAVES_LIVE"/*.dod 2>/dev/null || echo "(no .dod save files in $SAVES_LIVE)"
}

cmd_save_backup() {
  local slot="${1:?usage: save-backup <slot> <name>}" name="${2:?usage: save-backup <slot> <name>}"
  local src="$SAVES_LIVE/$slot.dod"
  [ -f "$src" ] || err "no such save: $src"
  mkdir -p "$SAVES_CORPUS"
  cp "$src" "$SAVES_CORPUS/$name.dod"
  echo "backed up $src -> $SAVES_CORPUS/$name.dod"
}

cmd_save_restore() {
  local name="${1:?usage: save-restore <name>}"
  local src="$(corpus_save_path "$name")"
  [ -f "$src" ] || err "no such backup: $src"
  [ -d "$SAVES_LIVE" ] || err "live Saves/ dir not found: $SAVES_LIVE"
  cp "$src" "$SAVES_LIVE/$name.dod"
  echo "restored $src -> $SAVES_LIVE/$name.dod"
}

cmd_save_restore_slot() {
  local name="${1:?usage: save-restore-slot <name> <NNN>}" slot="${2:?usage: save-restore-slot <name> <NNN>}"
  local src="$(corpus_save_path "$name")"
  [ -f "$src" ] || err "no such backup: $src"
  [ -d "$SAVES_LIVE" ] || err "live Saves/ dir not found: $SAVES_LIVE"
  printf -v slotname "save%03d.dod" "$slot"
  cp "$src" "$SAVES_LIVE/$slotname"
  echo "restored $src -> $SAVES_LIVE/$slotname"
}

cmd_cleanup() {
  wine_hygiene
  local left; left="$(wine_proc_count)"
  echo "wine processes remaining: $left"
  [ "$left" -eq 0 ] || err "cleanup incomplete — $left wine process(es) still alive"
  echo "cleanup: OK (0 stuck)"
}

# --- VM mode: the original under wine + Xvfb in the lima VM mm8orig, for ci-user (no gui/
# launchd domain, no TCC). Default when ~/mm8orig/mm8orig.yaml exists, force with OE_ORIGINAL_MODE=mac|vm.
# The mac path above stays for `mac-host`. Definition: project tooling ---
VM="mm8orig"
VM_YAML="${OE_ORIGINAL_VM_YAML:-$HOME/mm8orig/mm8orig.yaml}"
VM_GAME='$HOME/mm8'      # expanded inside the VM
VM_SHELL_PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"

vm_mode() {
  case "${OE_ORIGINAL_MODE:-auto}" in
    vm) return 0 ;;
    mac) return 1 ;;
    *) [ -f "$VM_YAML" ] ;;
  esac
}

# limactl daemons (hostagent, qemu, ssh masters) would inherit fd 9 and hold the GL lock after the job.
lima() { PATH="$VM_SHELL_PATH" limactl "$@" 9>&-; }

vm_running() { lima list --format '{{.Status}}' "$VM" 2>/dev/null | grep -qx Running; }

# Runs a bash snippet inside the VM.
vm_sh() { lima shell "$VM" bash -c "$1"; }

# A snippet with the X display and wine prefix set.
vm_wine_sh() {
  vm_sh "export DISPLAY=:1 WINEPREFIX=\$HOME/.wine-mm8 WINEDLLOVERRIDES='mscoree=;mshtml=' WINEDEBUG=-all; $1"
}

vm_start() {
  vm_running && return 0
  lima list -q 2>/dev/null | grep -qx "$VM" || err "VM $VM does not exist — run project tooling"
  lima start "$VM" 9>&- >/tmp/oe-original-vm-start.log 2>&1 || err "limactl start $VM failed: $(tail -3 /tmp/oe-original-vm-start.log)"
}

vm_stop() {
  lima list -q 2>/dev/null | grep -qx "$VM" || return 0
  vm_running || return 0
  vm_sh 'pkill -9 -x wineserver; pkill -9 -f "[m]m8.exe"; pkill -9 -x Xvfb; true' >/dev/null 2>&1 || true
  lima stop "$VM" >/tmp/oe-original-vm-stop.log 2>&1 || lima stop -f "$VM" >/dev/null 2>&1 || true
}

vm_game_ensure() {
  vm_sh "[ -f $VM_GAME/mm8.exe ]" 2>/dev/null && return 0
  [ -d "$GD" ] || err "game directory not found: $GD"
  echo "streaming the retail copy into the VM..."
  tar -C "$GD" -cf - . | lima shell "$VM" bash -c "mkdir -p $VM_GAME && tar -C $VM_GAME -xf -"
}

vm_launch() {
  vm_start
  vm_game_ensure
  vm_sh 'pkill -9 -x wineserver; pkill -9 -f "[m]m8.exe"; pkill -9 -x Xvfb; true' >/dev/null 2>&1 || true
  sleep 1
  vm_sh 'setsid nohup Xvfb :1 -screen 0 1024x768x'"${OE_ORIGINAL_XVFB_DEPTH:-24}"' </dev/null >/tmp/xvfb.log 2>&1 & sleep 2; pgrep -x Xvfb >/dev/null' \
    || err "Xvfb did not start"
  # wine's wineserver keeps the ssh session open, so the client never returns: bound it and detach in the VM
  vm_wine_sh "cd $VM_GAME && setsid -f nohup wine explorer /desktop=MM8,640x480 mm8.exe </dev/null >/tmp/mm8.log 2>&1" &
  local cpid=$!
  sleep 10
  pkill -P "$cpid" 2>/dev/null || true
  kill "$cpid" 2>/dev/null || true
  local waited=0
  while [ "$waited" -lt 120 ]; do
    vm_sh 'pgrep -f "[m]m8.exe" >/dev/null' 2>/dev/null && break
    sleep 2
    waited=$((waited + 2))
  done
  [ "$waited" -lt 120 ] || err "mm8.exe did not start within 120s — see /tmp/mm8.log in the VM"
  # the emulated CPU is slow: the main menu is interactive well after the process exists
  sleep "${OE_ORIGINAL_VM_BOOT_WAIT:-45}"
  echo "launched mm8.exe in VM $VM (Xvfb :1, 640x480 desktop)"
}

vm_shot() {
  local out="${1:-/tmp/oe-original-shot.png}"
  vm_wine_sh 'xwd -root | convert xwd:- -crop 640x480+0+0 +repage /tmp/oe-shot.png' || err "capture in the VM failed"
  lima copy "$VM:/tmp/oe-shot.png" "$out" >/dev/null
  assert_non_black "$out"
  echo "$out"
}

vm_click() {
  local rx="${1:?usage: click <rx> <ry>}" ry="${2:?usage: click <rx> <ry>}"
  vm_wine_sh "xdotool mousemove $((rx)) $((ry)); sleep 0.3; xdotool click 1"
  echo "click at render $rx,$ry"
}

vm_key() {
  local keystr="${1:?usage: key <string>}"
  case "$keystr" in
    return|enter) vm_wine_sh 'xdotool key Return' ;;
    escape|esc)   vm_wine_sh 'xdotool key Escape' ;;
    tab)          vm_wine_sh 'xdotool key Tab' ;;
    xkey:*)       vm_wine_sh "xdotool key $(printf '%q' "${keystr#xkey:}")" ;;
    *)            vm_wine_sh "xdotool type --delay 100 -- $(printf '%q' "$keystr")" ;;
  esac
  echo "sent key '$keystr'"
}

vm_key_hold() {
  local keystr="${1:?usage: key-hold <UP|DOWN|LEFT|RIGHT|code:N> <seconds>}" secs="${2:?usage: key-hold <UP|DOWN|LEFT|RIGHT|code:N> <seconds>}"
  local key
  case "$keystr" in
    UP) key=Up ;; DOWN) key=Down ;; LEFT) key=Left ;; RIGHT) key=Right ;;
    code:*) key="${keystr#code:}" ;;
    *) err "unknown key-hold key '$keystr' (want UP|DOWN|LEFT|RIGHT|code:N)" ;;
  esac
  vm_wine_sh "xdotool keydown $key; sleep $secs; xdotool keyup $key"
  echo "held $key for ${secs}s"
}

vm_health() {
  vm_running || err "health: VM $VM is not running (a launch starts it)"
  vm_sh 'echo "xvfb: $(pgrep -x Xvfb | wc -l) mm8.exe: $(pgrep -f "[m]m8.exe" | wc -l)"'
  echo "health: OK"
}

vm_save_list() { vm_start; vm_sh "ls -la $VM_GAME/Saves/*.dod 2>/dev/null || echo '(no .dod save files)'"; }

vm_save_backup() {
  local slot="${1:?usage: save-backup <slot> <name>}" name="${2:?usage: save-backup <slot> <name>}"
  vm_start
  mkdir -p "$(dirname "$SAVES_CORPUS/$name.dod")"
  lima copy "$VM:$(vm_sh "echo $VM_GAME")/Saves/$slot.dod" "$SAVES_CORPUS/$name.dod" >/dev/null
  echo "backed up VM Saves/$slot.dod -> $SAVES_CORPUS/$name.dod"
}

vm_save_put() {
  local name="${1:?usage: save-restore <name>}" dest="$2"
  local src="$(corpus_save_path "$name")"
  [ -f "$src" ] || err "no such backup: $src"
  vm_start
  vm_game_ensure
  lima copy "$src" "$VM:$(vm_sh "echo $VM_GAME")/Saves/$dest" >/dev/null
  echo "restored $src -> VM Saves/$dest"
}

# Copies any host file into the VM's Saves/ under the given name, and a VM save out to any host path.
vm_file_put() {
  local src="${1:?usage: vm-put <host-file> <saves-name>}" dest="${2:?usage: vm-put <host-file> <saves-name>}"
  [ -f "$src" ] || err "no such file: $src"
  vm_start
  vm_game_ensure
  lima copy "$src" "$VM:$(vm_sh "echo $VM_GAME")/Saves/$dest" >/dev/null
  echo "put $src -> VM Saves/$dest"
}

vm_file_get() {
  local name="${1:?usage: vm-get <saves-name> <host-file>}" dest="${2:?usage: vm-get <saves-name> <host-file>}"
  vm_start
  lima copy "$VM:$(vm_sh "echo $VM_GAME")/Saves/$name" "$dest" >/dev/null
  echo "got VM Saves/$name -> $dest"
}

vm_cleanup() {
  vm_stop
  echo "cleanup: OK (VM $VM stopped)"
}

# One job in one call: start the VM, put the save in a slot, load it through the menus, write the PNG,
# stop the VM on any exit.
vm_capture() {
  local name="${1:?usage: capture <save-name> [slot]}" slot="${2:-9}"
  local out="$PRIV/scripts/game-explorer/capture/out/original-${name//\//-}.png"
  mkdir -p "$(dirname "$out")"
  trap 'vm_stop' EXIT
  vm_launch
  vm_save_put "$name" "$(printf 'save%03d.dod' "$slot")"
  # Escape skips any intro, then Load Game, the slot row (row 1 is the pinned Autosave), Load.
  vm_key escape >/dev/null
  vm_click 567 256 >/dev/null
  sleep 1
  local row
  row=$(( 1 + $(vm_sh "cd $VM_GAME/Saves && n=0; for f in save*.dod; do k=\${f#save}; k=\${k%.dod}; [ \"\$((10#\$k))\" -le $slot ] && n=\$((n+1)); done; echo \$n" | tr -d '[:space:]') ))
  vm_click 175 "$(( 214 + 24 * (row - 1) ))" >/dev/null
  sleep 1
  vm_click 395 403 >/dev/null
  sleep "${OE_ORIGINAL_VM_LOAD_WAIT:-30}"
  vm_shot "$out"
}

main() {
  local sub="${1:-}"
  [ -n "$sub" ] || err "usage: oe-original.sh <capture|launch|shot|click|key|key-hold|health|capture-probe|save-list|save-backup|save-restore|save-restore-slot|cleanup>"
  shift
  if vm_mode; then
    case "$sub" in
      launch) trap '[ $? -eq 0 ] || vm_stop' EXIT; vm_launch "$@" ;;
      shot) vm_shot "$@" ;;
      click) vm_click "$@" ;;
      key) vm_key "$@" ;;
      key-hold) vm_key_hold "$@" ;;
      health) vm_health "$@" ;;
      capture-probe) echo "capture-probe: OK (VM mode captures from Xvfb, no TCC)" ;;
      save-list) vm_save_list "$@" ;;
      save-backup) vm_save_backup "$@" ;;
      save-restore) vm_save_put "${1:?usage: save-restore <name>}" "${1}.dod" ;;
      save-restore-slot) vm_save_put "${1:?usage: save-restore-slot <name> <NNN>}" "$(printf 'save%03d.dod' "${2:?usage: save-restore-slot <name> <NNN>}")" ;;
      cleanup) vm_cleanup "$@" ;;
      capture) vm_capture "$@" ;;
      vm-put) vm_file_put "$@" ;;
      vm-get) vm_file_get "$@" ;;
      vm-sh) vm_start; vm_wine_sh "${1:?usage: vm-sh <snippet>}" ;;
      *) err "unknown subcommand: $sub" ;;
    esac
    return
  fi
  case "$sub" in
    launch) cmd_launch "$@" ;;
    shot) cmd_shot "$@" ;;
    click) cmd_click "$@" ;;
    key) cmd_key "$@" ;;
    key-hold) cmd_key_hold "$@" ;;
    health) cmd_health "$@" ;;
    capture-probe) cmd_capture_probe "$@" ;;
    save-list) cmd_save_list "$@" ;;
    save-backup) cmd_save_backup "$@" ;;
    save-restore) cmd_save_restore "$@" ;;
    save-restore-slot) cmd_save_restore_slot "$@" ;;
    cleanup) cmd_cleanup "$@" ;;
    *) err "unknown subcommand: $sub" ;;
  esac
}

main "$@"
