#!/usr/bin/env python3
"""The pictures at the edges of two faults, by their sizes: what the encoder did where a fault begins and ends.

usage: python3 -I edge_frames.py <ladders dir> --out <new dir>

<ladders dir> has make_ladder.py's ladders none, starved and packetloss, with their media. For the
rung that carries the faults it lists, with ffprobe, every picture of three segments: its place in
the segment in presentation order, its program frame (the frame of the ladder's programme, which
the reports count in), its type, its size and where it starts in the file:

  the starved segment and the one after it, in none and in starved
      An encoder that is told a quantizer for a span of frames reaches it and leaves it over
      several pictures. The sizes show over which.
  the segment of the cut packets, in none, and in packetloss as it was before the cut
      (the file with the bytes of <segment>.cut put back). The picture whose bytes hold the first
      byte cut is named, and the picture stored before it in the file.

Writes <out>/frames.tsv, <out>/summary.txt and <out>/cmd.txt. Python 3 standard library and ffprobe.
"""
import json, os, subprocess, sys, tempfile


def probe(path, log):
    cmd = ["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
           "packet=pts,pos,size,flags", "-of", "csv=p=0", path]
    log.append(" ".join(cmd[:-1] + [os.path.basename(os.path.dirname(os.path.dirname(path))) + "/" +
                                    os.path.basename(os.path.dirname(path)) + "/" + os.path.basename(path)]))
    out = subprocess.run(cmd, stdin=subprocess.DEVNULL, capture_output=True, text=True, check=True).stdout
    packets = []
    for line in out.splitlines():
        c = line.split(",")
        if len(c) >= 4 and c[0].lstrip("-").isdigit():
            packets.append({"pts": int(c[0]), "size": int(c[1]), "pos": int(c[2]), "key": c[3].startswith("K")})
    order = sorted(range(len(packets)), key=lambda i: packets[i]["pts"])
    for place, i in enumerate(order):
        packets[i]["place"] = place
    return packets


def first_frame(layout, main_segment):
    """The program frame of a main segment's first picture: the ad's frames come after after_main_segment segments."""
    n = main_segment * layout["segment_frames"]
    ad = layout["ad"]
    if main_segment >= ad["after_main_segment"]:
        n += ad["segments"] * layout["segment_frames"]
    return n


def main():
    args = sys.argv[1:]
    if len(args) != 3 or args[1] != "--out":
        print(__doc__)
        return 2
    root, out = args[0], args[2]
    if os.path.exists(out) and os.listdir(out):
        sys.exit(f"edge_frames.py: {out} is not empty")
    os.makedirs(out, exist_ok=True)
    lay = {n: json.load(open(os.path.join(root, n, "layout.json"), encoding="utf-8")) for n in ("none", "starved", "packetloss")}
    starved, loss = lay["starved"]["fault"], lay["packetloss"]["fault"]
    rung = starved["rung"]
    log, rows, text = [], [], []

    def listing(ladder, segment, path=None):
        path = path or os.path.join(root, ladder, rung, f"main_{segment:03d}.ts")
        packets = probe(path, log)
        base = first_frame(lay[ladder], segment)
        for p in sorted(packets, key=lambda p: p["place"]):
            rows.append((ladder, rung, segment, p["place"], base + p["place"], "key" if p["key"] else "", p["size"], p["pos"]))
        return packets, base

    s = starved["main_segment"]
    text.append(f"The starved segment is main segment {s} of {rung}, program frames {starved['frames'][0]} to "
                f"{starved['frames'][1] - 1}, at QP {starved['qp']}.")
    for segment in (s, s + 1):
        a, base = listing("none", segment)
        b, _ = listing("starved", segment)
        ka, kb = next(p for p in a if p["place"] == 0), next(p for p in b if p["place"] == 0)
        text.append(f"Main segment {segment}: its first picture, program frame {base}, has {ka['size']} bytes in none and "
                    f"{kb['size']} in starved ({100.0 * kb['size'] / ka['size']:.1f}%); the segment's pictures have "
                    f"{sum(p['size'] for p in a)} bytes in none and {sum(p['size'] for p in b)} in starved.")
        sa, sb = sorted(a, key=lambda p: p["place"]), sorted(b, key=lambda p: p["place"])
        ratios = [(base + i, sb[i]["size"] / sa[i]["size"]) for i in range(min(len(sa), len(sb)))]
        first_half = next((f for f, r in ratios if r < 0.5), None)
        text.append(f"  the first picture of it with less than half its size in none: program frame {first_half}; "
                    f"pictures 0 to 15 as a share of none's: " + " ".join(f"{r:.2f}" for _, r in ratios[:16]))
    c = loss["main_segment"]
    cut = loss["cut"]
    a, base = listing("none", c)
    big = max((p for p in a if not p["key"]), key=lambda p: p["size"])
    text.append(f"The cut packets are in main segment {c} of {rung}, program frames {loss['frames'][0]} to "
                f"{loss['frames'][1] - 1}: {cut['packets']} packets, bytes {cut['first_byte']} to {cut['last_byte']} of a file of "
                f"{cut['bytes_before']} bytes.")
    text.append(f"In none the segment's largest picture that is not a key frame is program frame {base + big['place']}, "
                f"{big['size']} bytes, starting at byte {big['pos']} of {os.path.getsize(os.path.join(root, 'none', rung, f'main_{c:03d}.ts'))}.")
    damaged = os.path.join(root, "packetloss", rung, f"main_{c:03d}.ts")
    data, removed = open(damaged, "rb").read(), open(damaged + ".cut", "rb").read()
    whole = data[:cut["first_byte"]] + removed + data[cut["first_byte"]:]
    if len(whole) != cut["bytes_before"]:
        sys.exit("edge_frames.py: the bytes cut do not make the file whole")
    with tempfile.TemporaryDirectory() as tmp:
        d = os.path.join(tmp, "packetloss", rung)
        os.makedirs(d)
        path = os.path.join(d, f"main_{c:03d}.ts")
        open(path, "wb").write(whole)
        b, base = listing("packetloss", c, path)
    by_pos = sorted(b, key=lambda p: p["pos"])
    hit = [p for i, p in enumerate(by_pos) if p["pos"] <= cut["first_byte"] and
           (i + 1 == len(by_pos) or by_pos[i + 1]["pos"] > cut["first_byte"])][0]
    largest = max((p for p in b if not p["key"]), key=lambda p: p["size"])
    text.append(f"In packetloss before the cut, the first byte cut lies in the picture of program frame {base + hit['place']}"
                f"{' (a key frame)' if hit['key'] else ''}, {hit['size']} bytes, which starts at byte {hit['pos']}; the "
                f"segment's largest picture that is not a key frame is program frame {base + largest['place']}, {largest['size']} bytes.")
    at = by_pos.index(hit)
    if at > 0:
        before = by_pos[at - 1]
        text.append(f"The picture stored before it in the file is that of program frame {base + before['place']}, "
                    f"{before['size']} bytes, which starts at byte {before['pos']}.")
    with open(os.path.join(out, "frames.tsv"), "w", encoding="utf-8") as f:
        f.write("ladder\trung\tmain_segment\tplace_in_segment\tprogram_frame\tkey\tbytes\tfirst_byte_in_file\n")
        for r in rows:
            f.write("\t".join(str(x) for x in r) + "\n")
    open(os.path.join(out, "summary.txt"), "w", encoding="utf-8").write("\n".join(text) + "\n")
    open(os.path.join(out, "cmd.txt"), "w", encoding="utf-8").write("\n".join(log) + "\n")
    print("\n".join(text))
    return 0


if __name__ == "__main__":
    sys.exit(main())
