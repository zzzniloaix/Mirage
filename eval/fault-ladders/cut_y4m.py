#!/usr/bin/env python3
"""Copies the first N frames of a YUV4MPEG2 stream on stdin to a file, byte for byte.

usage: <producer> | python3 -I cut_y4m.py <frames> <out.y4m>

Reads the stream header, takes the frame size from W, H and C (4:2:0 8-bit only),
and copies the header and N frames, each with its FRAME line. Stops reading then,
so a producer upstream ends on a closed pipe. Prints the header and the counts.
"""
import re, sys


def main():
    n, out = int(sys.argv[1]), sys.argv[2]
    src = sys.stdin.buffer
    head = src.readline()
    if not head.startswith(b"YUV4MPEG2 "):
        sys.exit("cut_y4m.py: not a YUV4MPEG2 stream")
    text = head.decode("ascii").strip()
    w = int(re.search(r" W(\d+)", text).group(1))
    h = int(re.search(r" H(\d+)", text).group(1))
    c = re.search(r" C(\S+)", text)
    if c and not c.group(1).startswith("420") or (c and re.search(r"p\d+", c.group(1))):
        sys.exit(f"cut_y4m.py: colour space {c.group(1)} is not 8-bit 4:2:0")
    size = w * h * 3 // 2
    done = 0
    with open(out, "wb") as f:
        f.write(head)
        while done < n:
            line = src.readline()
            if not line:
                break
            if not line.startswith(b"FRAME"):
                sys.exit(f"cut_y4m.py: frame {done}: no FRAME line")
            f.write(line)
            left = size
            while left:
                b = src.read(min(left, 1 << 22))
                if not b:
                    sys.exit(f"cut_y4m.py: frame {done} is cut short")
                f.write(b)
                left -= len(b)
            done += 1
    print(f"header: {text}")
    print(f"frames copied: {done} of {n} asked, {size} bytes each")


if __name__ == "__main__":
    main()
