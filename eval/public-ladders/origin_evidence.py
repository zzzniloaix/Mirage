#!/usr/bin/env python3
"""The measurements behind the scorer's time origin (docs/DECISIONS.md D-133 (a)).

usage: python3 -I origin_evidence.py --out <new dir> [--after <mirage_vmaf>] [--before <mirage_vmaf>]
           [--pts-shift-report <ladder report> --pts-shift-pair N]
           [--x36-report <ladder report> --x36-low-pair N --x36-hd-pair N --x36-hq-pair N]
           [--offsets-report <ladder report> --offsets-pair N --offsets-name NAME [--offsets -2,-1,0,1,2]]
           [--only synthetic,pts_shift,x36_low,x36_hd,x36_hq,offsets] [--ffmpeg ffmpeg] [--ffprobe ffprobe]
           [--threads 8] [--seconds 45]

Four cases, each in <out>/<case>/ with every command, its exit status and its
log, and <out>/summary.json and summary.txt with the figures:

  synthetic   Two MPEG-TS clips of FFmpeg's testsrc2, made here: a reference with
              video alone, and the same pictures at a higher quantizer in a file
              whose audio starts 0.48 s before its video. Scored as an explicit
              pair by mirage_vmaf (--before and --after) and by FFmpeg's libvmaf
              filter.
  pts_shift   One pair of a public ladder whose rungs' video starts at the same
              timestamp and whose audio does not: the reference and the distorted
              input of pair N of a ladder report (mirage_vmaf --ladder). Scored by
              FFmpeg's libvmaf filter and, as an explicit pair, by mirage_vmaf
              (--before and --after); the ladder report's own scores of the pair
              are set beside FFmpeg's, frame by frame.
  x36_low     A rung at half the reference's frame rate, of a public ladder whose
              rungs of the two frame rates start a frame of the faster one apart:
              FFmpeg's libvmaf with the rung's frame j set against the
              reference's frame 2 j + o, for o from -4 to 1, over the first
              --seconds seconds. The o at which the two frames have the same
              timestamp is computed from the streams' first timestamps.
  x36_hd      A rung at the reference's frame rate, of the same ladder: FFmpeg's
              libvmaf with the rung's frame k set against the reference's frame
              k + s, for s from -2 to 2, over the first --seconds seconds.
  x36_hq      Another rung at the reference's frame rate, of the same ladder, the
              same way, for s from -3 to 1.
  offsets     Pair N of any ladder report, measured as x36_hd and x36_low are, at the
              offsets --offsets gives, in <out>/<NAME>/: for a ladder to set beside
              the one above. Where a rung's pictures go with its timestamps, the
              offset of equal timestamps is the one with the highest mean.

FFmpeg's side is the command of eval/consistency/vmafdelta.py: the distorted
input first, scaled to the reference's size with bicubic interpolation, both in
yuv420p, no audio, model vmaf_v0.6.1. A shift is made by passing each input's
frames from a given index on (trim, select) and numbering both anew (setpts=N),
so that libvmaf pairs them in order; nothing else differs between the runs of a
case. Reads the network for the two public cases. Python 3 standard library.
"""
import fractions, hashlib, json, math, os, shlex, subprocess, sys, time

MODEL = "vmaf_v0.6.1"
SHOWN = {}   # a program's path -> how cmd.txt names it, so that no path of this machine is recorded


def die(msg):
    sys.exit("origin_evidence.py: " + msg)


class Case:
    def __init__(self, out, name):
        self.dir = os.path.join(out, name)
        os.makedirs(self.dir)
        self.cmd = open(os.path.join(self.dir, "cmd.txt"), "w", encoding="utf-8")

    def run(self, argv, log):
        t0 = time.monotonic()
        with open(os.path.join(self.dir, log), "wb") as f:
            p = subprocess.run(argv, cwd=self.dir, stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT)
        shown = shlex.join([SHOWN.get(x, x) for x in argv])
        self.cmd.write(f"{shown}\n  exit {p.returncode}, {time.monotonic() - t0:.1f} s, log {log}\n")
        self.cmd.flush()
        return p.returncode

    def path(self, name):
        return os.path.join(self.dir, name)


def graph(width, height, pre_dis, pre_ref, threads, log_name):
    return (f"[0:v]{pre_dis}scale={width}:{height}:flags=bicubic,format=yuv420p[d];"
            f"[1:v]{pre_ref}format=yuv420p[r];"
            f"[d][r]libvmaf=model=version={MODEL}:n_threads={threads}:log_fmt=json:log_path={log_name}")


def ffmpeg_vmaf(case, a, ref, dis, width, height, pre_dis, pre_ref, name):
    argv = [a["ffmpeg"], "-hide_banner", "-nostdin", "-nostats", "-v", "error", "-i", dis, "-i", ref, "-an",
            "-lavfi", graph(width, height, pre_dis, pre_ref, a["threads"], name + ".json"), "-f", "null", "-"]
    # At -v error a line in the log is an error ffmpeg went on after: a read of a public stream
    # that timed out, after which the hls demuxer skips the segment and the frames no longer line
    # up. Such a run says nothing about the stream: it is run again, its log kept.
    for attempt in range(1, 4):
        status = case.run(argv, name + ".log")
        if status == 0 and os.path.getsize(case.path(name + ".log")) == 0:
            break
        os.replace(case.path(name + ".log"), case.path(f"{name}.failed-attempt-{attempt}.log"))
        if os.path.exists(case.path(name + ".json")):
            os.remove(case.path(name + ".json"))
        if attempt < 3:
            time.sleep(60)
    else:
        return {"exit": status, "failed": "errors in ffmpeg's log in three attempts"}
    if not os.path.exists(case.path(name + ".json")):
        return {"exit": status}
    scores = [f["metrics"]["vmaf"] for f in json.load(open(case.path(name + ".json"), encoding="utf-8"))["frames"]]
    return dict({"exit": status}, **stats(scores)), scores


def stats(scores):
    if not scores:
        return {"frames": 0}
    return {"frames": len(scores), "mean": sum(scores) / len(scores), "min": min(scores),
            "below_5": sum(1 for s in scores if s < 5.0)}


def mirage_pair(case, binary, ref, dis, name, frames=None):
    argv = [binary, "--ref", ref, "--dis", dis, "--out", name + ".json"]
    if frames:
        argv += ["--frames", str(frames)]
    status = case.run(argv, name + ".log")
    if not os.path.exists(case.path(name + ".json")):
        return {"exit": status}, []
    doc = json.load(open(case.path(name + ".json"), encoding="utf-8"))
    scores = [f["vmaf"] for f in doc.get("frames", [])]
    al = doc.get("alignment") or {}
    out = dict({"exit": status, "paired": al.get("paired"), "failed": al.get("failed"),
                "timestamp_origin": al.get("timestamp_origin"),
                "reference_start_from": (al.get("reference") or {}).get("start_from"),
                "distorted_start_from": (al.get("distorted") or {}).get("start_from"),
                "first_pair": [doc["frames"][0]["ref_index"], doc["frames"][0]["dis_index"]] if doc.get("frames") else None},
               **stats(scores))
    return out, scores


def largest_difference(a, b):
    """The largest absolute difference of two score lists of one length, else None."""
    if not a or len(a) != len(b):
        return None
    return max(abs(x - y) for x, y in zip(a, b))


def video_start(case, a, url, name):
    """The first timestamp and the frame rate of an input's video stream, as ffprobe reads them."""
    argv = [a["ffprobe"], "-v", "error", "-select_streams", "v:0", "-show_entries",
            "stream=start_time,r_frame_rate,width,height", "-of", "json", url]
    case.run(argv, name + ".probe.json")
    try:
        st = json.load(open(case.path(name + ".probe.json"), encoding="utf-8"))["streams"][0]
    except (ValueError, KeyError, IndexError):
        die(f"ffprobe gave no video stream for {url}")
    return fractions.Fraction(st["start_time"]), fractions.Fraction(st["r_frame_rate"]), st["width"], st["height"]


def pair_of(report, index):
    doc = json.load(open(report, encoding="utf-8"))
    p = next(x for x in doc["pairs"] if x["index"] == index)
    return doc["reference"]["url"], p["dis"]["url"], [f["vmaf"] for f in p["frames"]], p


def case_synthetic(out, a):
    c = Case(out, "synthetic")
    src = "testsrc2=size=320x180:rate=25:duration=4"
    common = ["-c:v", "libx264", "-preset", "veryfast", "-g", "25", "-pix_fmt", "yuv420p"]
    c.run([a["ffmpeg"], "-hide_banner", "-nostdin", "-y", "-v", "error", "-f", "lavfi", "-i", src,
           *common, "-qp", "18", "-f", "mpegts", "ref.ts"], "make_ref.log")
    c.run([a["ffmpeg"], "-hide_banner", "-nostdin", "-y", "-v", "error", "-f", "lavfi", "-i", src,
           "-f", "lavfi", "-i", "sine=frequency=440:duration=4.48", "-filter_complex", "[0:v]setpts=PTS+0.48/TB[v]",
           "-map", "[v]", "-map", "1:a", *common, "-qp", "30", "-c:a", "aac", "-b:a", "64k", "-f", "mpegts",
           "dis.ts"], "make_dis.log")
    res = {"clips": "ref.ts: video alone; dis.ts: the same pictures at QP 30, its audio starting 0.48 s before "
                    "its video"}
    ff = ffmpeg_vmaf(c, a, "ref.ts", "dis.ts", 320, 180, "", "", "ffmpeg")
    res["ffmpeg"], ff_scores = ff if isinstance(ff, tuple) else (ff, [])
    for label in ("before", "after"):
        if a.get(label):
            res["mirage_" + label], scores = mirage_pair(c, a[label], "ref.ts", "dis.ts", "mirage_" + label)
            res["mirage_" + label]["largest_difference_from_ffmpeg"] = largest_difference(scores, ff_scores)
    return res


def case_pts_shift(out, a):
    c = Case(out, "pts_shift")
    ref, dis, ladder_scores, p = pair_of(a["pts_shift_report"], a["pts_shift_pair"])
    _, _, w, h = video_start(c, a, ref, "ref")
    res = {"reference": ref, "distorted": dis,
           "ladder_report_pair": dict({"index": a["pts_shift_pair"],
                                       "timestamp_origin": p["alignment"]["timestamp_origin"],
                                       "paired": p["alignment"]["paired"], "failed": p["alignment"]["failed"]},
                                      **stats(ladder_scores))}
    ff = ffmpeg_vmaf(c, a, ref, dis, w, h, "", "", "ffmpeg")
    res["ffmpeg"], ff_scores = ff if isinstance(ff, tuple) else (ff, [])
    res["ladder_report_pair"]["largest_difference_from_ffmpeg"] = largest_difference(ladder_scores, ff_scores)
    for label in ("before", "after"):
        if a.get(label):
            res["mirage_" + label], scores = mirage_pair(c, a[label], ref, dis, "mirage_" + label)
            res["mirage_" + label]["largest_difference_from_ffmpeg"] = largest_difference(scores, ff_scores)
    return res


def case_x36(out, a, name, pair, offsets, report=None):
    c = Case(out, name)
    ref, dis, _, p = pair_of(report or a["x36_report"], pair)
    rs, rr, w, h = video_start(c, a, ref, "ref")
    ds, dr, _, _ = video_start(c, a, dis, "dis")
    step = rr / dr                       # reference frames per distorted frame: 2 or 1
    if step.denominator != 1:
        die(f"{name}: the reference's frame rate {rr} is not a multiple of the rung's {dr}")
    step = int(step)
    equal = (ds - rs) * rr               # the reference frame that has the rung's first timestamp
    res = {"reference": ref, "distorted": dis, "reference_first_pts": float(rs), "distorted_first_pts": float(ds),
           "reference_frame_rate": str(rr), "distorted_frame_rate": str(dr),
           "pairing": f"the rung's frame j against the reference's frame {step} j + o" if step > 1
                      else "the rung's frame k against the reference's frame k + o",
           "offset_of_equal_timestamps": float(equal) if equal.denominator != 1 else int(equal),
           "seconds": a["seconds"], "runs": []}
    n = int(a["seconds"] * dr)
    for o in offsets:
        j0 = max(0, math.ceil(-o / step))          # the rung's first frame that has a partner
        first = step * j0 + o                      # its partner
        pre_dis = f"trim=start_frame={j0},setpts=N/({dr}*TB),trim=end_frame={n},"
        pick = f"select='gte(n\\,{first})*not(mod(n-{first}\\,{step}))'," if step > 1 else f"trim=start_frame={first},"
        pre_ref = f"{pick}setpts=N/({dr}*TB),trim=end_frame={n},"
        tag = f"o{o:+d}".replace("+", "p").replace("-", "m")
        ff = ffmpeg_vmaf(c, a, ref, dis, w, h, pre_dis, pre_ref, tag)
        r = ff[0] if isinstance(ff, tuple) else ff
        res["runs"].append(dict({"o": o, "rung_first_frame": j0, "reference_first_frame": first}, **r))
    done = [r for r in res["runs"] if r.get("frames")]
    if done:
        best = max(done, key=lambda r: r["mean"])
        res["offset_with_the_highest_mean"] = best["o"]
    return res


def main():
    args = sys.argv[1:]
    if not args or "--help" in args:
        print(__doc__)
        return
    opt = lambda k, d=None: args[args.index(k) + 1] if k in args else d
    a = {"ffmpeg": opt("--ffmpeg", "ffmpeg"), "ffprobe": opt("--ffprobe", "ffprobe"), "threads": int(opt("--threads", "8")),
         "seconds": int(opt("--seconds", "45")), "after": opt("--after"), "before": opt("--before"),
         "pts_shift_report": opt("--pts-shift-report"), "pts_shift_pair": int(opt("--pts-shift-pair", "-1")),
         "x36_report": opt("--x36-report"), "x36_low_pair": int(opt("--x36-low-pair", "-1")),
         "x36_hd_pair": int(opt("--x36-hd-pair", "-1")), "x36_hq_pair": int(opt("--x36-hq-pair", "-1")),
         "offsets_report": opt("--offsets-report"), "offsets_pair": int(opt("--offsets-pair", "-1")),
         "offsets_name": opt("--offsets-name", "offsets"),
         "offsets": [int(x) for x in opt("--offsets", "-2,-1,0,1,2").split(",")]}
    for k in ("after", "before", "pts_shift_report", "x36_report", "offsets_report"):
        if a[k]:
            a[k] = os.path.abspath(a[k])
    programs = {}
    for k in ("before", "after"):
        if a[k]:
            SHOWN[a[k]] = f"<mirage_vmaf {k}>"
            programs[k] = hashlib.sha256(open(a[k], "rb").read()).hexdigest()
    out = opt("--out") or die("--out is needed")
    if os.path.exists(out) and os.listdir(out):
        die(f"{out} is not empty")
    os.makedirs(out, exist_ok=True)
    only = (opt("--only") or "synthetic,pts_shift,x36_low,x36_hd,x36_hq,offsets").split(",")
    summary = {"started_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), "model": MODEL,
               "mirage_vmaf_sha256": programs, "cases": {}}
    v = subprocess.run([a["ffmpeg"], "-hide_banner", "-version"], capture_output=True, text=True).stdout.splitlines()
    summary["ffmpeg"] = v[0] if v else None
    if "synthetic" in only:
        summary["cases"]["synthetic"] = case_synthetic(out, a)
    if "pts_shift" in only and a["pts_shift_report"]:
        summary["cases"]["pts_shift"] = case_pts_shift(out, a)
    if "x36_low" in only and a["x36_report"] and a["x36_low_pair"] >= 0:
        summary["cases"]["x36_low"] = case_x36(out, a, "x36_low", a["x36_low_pair"], [-4, -3, -2, -1, 0, 1])
    if "x36_hd" in only and a["x36_report"] and a["x36_hd_pair"] >= 0:
        summary["cases"]["x36_hd"] = case_x36(out, a, "x36_hd", a["x36_hd_pair"], [-2, -1, 0, 1, 2])
    if "x36_hq" in only and a["x36_report"] and a["x36_hq_pair"] >= 0:
        summary["cases"]["x36_hq"] = case_x36(out, a, "x36_hq", a["x36_hq_pair"], [-3, -2, -1, 0, 1])
    if "offsets" in only and a["offsets_report"] and a["offsets_pair"] >= 0:
        summary["cases"][a["offsets_name"]] = case_x36(out, a, a["offsets_name"], a["offsets_pair"], a["offsets"],
                                                       a["offsets_report"])
    summary["finished_utc"] = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    with open(os.path.join(out, "summary.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1, sort_keys=True)
        f.write("\n")
    lines = []
    for name, res in summary["cases"].items():
        lines.append(f"== {name}")
        for k in ("ffmpeg", "ladder_report_pair", "mirage_before", "mirage_after"):
            if k in res:
                r = res[k]
                lines.append(f"  {k}: " + ", ".join(f"{x} {r[x]:.6g}" if isinstance(r[x], float) else f"{x} {r[x]}"
                                                   for x in sorted(r)))
        for r in res.get("runs", []):
            lines.append(f"  o {r['o']:+d}: " + ", ".join(f"{x} {r[x]:.3f}" if isinstance(r[x], float) else f"{x} {r[x]}"
                                                        for x in ("frames", "mean", "min", "below_5", "exit") if x in r))
        for k in ("offset_of_equal_timestamps", "offset_with_the_highest_mean", "reference_first_pts",
                  "distorted_first_pts"):
            if k in res:
                lines.append(f"  {k}: {res[k]}")
    with open(os.path.join(out, "summary.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
