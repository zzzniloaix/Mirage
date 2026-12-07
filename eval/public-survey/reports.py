"""Reads the reports of a scan directory, as scan.py wrote them (<id>.json) or as they are
committed (<id>.json.xz). Used by survey_table.py, dash_recheck.py, fix_effect.py and
validator/compare_hls.py. Python 3 standard library only."""
import json, lzma, os


def report_path(directory, ident):
    """The path of <ident>'s report in a scan directory, plain or xz; None when there is none."""
    for name in (ident + ".json", ident + ".json.xz"):
        p = os.path.join(directory, name)
        if os.path.exists(p):
            return p
    return None


def load(path):
    """A report, from <id>.json or <id>.json.xz."""
    if path.endswith(".xz"):
        with lzma.open(path, "rt", encoding="utf-8") as f:
            return json.load(f)
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def report_ids(directory, prefix=""):
    """The ids that have a report in a scan directory, sorted."""
    ids = set()
    for name in os.listdir(directory):
        for ext in (".json.xz", ".json"):
            if name.endswith(ext) and name.startswith(prefix):
                ids.add(name[:-len(ext)])
                break
    return sorted(ids)
