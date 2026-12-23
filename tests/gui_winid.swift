// For the window checks (tests/gui_run.py): prints
// "<window id> <layer> <x> <y> <width> <height> <on screen>" for every window
// the process with the given id owns, so that `screencapture -l <window id>`
// captures the player's own window and nothing else. It reads ids and bounds
// only (CGWindowListCopyWindowInfo), no pixels and no window titles.
//
//     swiftc -O tests/gui_winid.swift -o <program>
//     <program> <process id>
import CoreGraphics
import Foundation

guard CommandLine.arguments.count > 1, let pid = Int(CommandLine.arguments[1]) else { exit(2) }
let opts: CGWindowListOption = [.optionAll]
guard let list = CGWindowListCopyWindowInfo(opts, kCGNullWindowID) as? [[String: Any]] else { exit(3) }
for w in list {
    guard let owner = w[kCGWindowOwnerPID as String] as? Int, owner == pid else { continue }
    let id = w[kCGWindowNumber as String] as? Int ?? -1
    let layer = w[kCGWindowLayer as String] as? Int ?? -1
    let b = w[kCGWindowBounds as String] as? [String: Any] ?? [:]
    let on = w[kCGWindowIsOnscreen as String] as? Bool ?? false
    print("\(id) \(layer) \(b["X"] ?? 0) \(b["Y"] ?? 0) \(b["Width"] ?? 0) \(b["Height"] ?? 0) \(on)")
}
