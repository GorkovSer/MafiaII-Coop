"""Closed private Joe fixtures only; never issue physical or gameplay grants.

The two profiles are checked against the source-controlled test inputs after
normal exit. Even a byte match is not proof of what the engine consumed.
"""
import hashlib
import io
import json
from pathlib import Path
import re
import stat
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
try:
    from audit_save_envelope import audit as envelope
    from joe_attempt_audit import audit, require
    from save_load_audit import MAX_SCAN_BYTES, audit_stream
finally:
    sys.path.pop(0)


def bounded(root, relative, limit):
    """Reject indirection inside each local fixture. No log-supplied paths."""
    item = root
    for part in (None, *Path(relative).parts):
        if part is not None:
            item = item / part
        info = item.lstat()
        require(not stat.S_ISLNK(info.st_mode) and
                not getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT,
                "fixture indirection")
    require(stat.S_ISREG(info.st_mode) and info.st_size <= limit, "fixture file budget")
    with item.open("rb") as reader:
        body = reader.read(limit + 1)
    require(len(body) == info.st_size, "fixture changed length")
    return body


def approved_catalog(directory):
    manifest = json.loads(bounded(directory, "story-save.json", 4096))
    package = bounded(directory, "story-save.zip", 8 << 20)
    require(isinstance(manifest, dict) and manifest.get("schema") == 1 and
            manifest.get("file") == "story-save.zip" and manifest.get("file_count") == 7 and
            hashlib.sha256(package).hexdigest() == manifest.get("sha256"), "test input mismatch")
    catalog = {}
    # Never extract or open any other entries. Accept only the three known
    # filenames under the exact decimal test-profile folder in the manifest ZIP.
    with zipfile.ZipFile(io.BytesIO(package)) as source:
        require(len(source.infolist()) == 7, "unexpected package layout")
        for entry in source.infolist():
            if not re.fullmatch(r"Mafia II/Saves/[0-9]{1,20}/sav(1|100|200)\.dat", entry.filename):
                continue
            require(entry.file_size <= 2 << 20 and entry.filename not in catalog,
                    "unexpected save entry")
            info = envelope(source.read(entry))
            require(info["version"] == 24, "unexpected envelope version")
            catalog[entry.filename] = (info["candidate_save_id"], info["file_sha256"])
    require(len(catalog) == 3 and len({Path(name).parent for name in catalog}) == 1 and
            len({key for key, _ in catalog.values()}) == 3, "ambiguous save candidates")
    return catalog


def closed(log, catalog, host):
    session = log.parent
    require(log.name == "probe.log", "closed session required")
    result = json.loads(bounded(session, "launch-result.json", 4096).decode("utf-8-sig"))
    require(isinstance(result, dict) and result.get("waited_for_exit") is True and
            all(type(result.get(k)) is int and result[k] == 0 for k in
                ("launcher_exit", "child_exit_code", "original_profile_changed_files")),
            "normal exit and preserved original profile required")
    data = bounded(session, "probe.log", MAX_SCAN_BYTES)
    process = re.findall(rb"(?m)^process_id=([1-9][0-9]{0,9})\r?$", data)
    require(len(process) == 1 and int(process[0]) <= 0xffffffff, "ambiguous observer process")
    summary, body = audit(io.BytesIO(data), followup=True)
    require(summary["loads"] == [dict(mode=2, active=True, done=True, failed=False)],
            "one observed Continue required")
    # The host must cover the entire cutscene. The guest trace is consumed
    # ONLY through Joe's own terminal, never as a source for garage activation.
    if host:
        require(body and summary["restore_covered_garage"], "host route not covered")
    else:
        _, body = audit(io.BytesIO(data))
    read, = audit_stream(io.BytesIO(data))["calls"]
    for name, (_, expected) in catalog.items():
        actual = bounded(session, Path("profile-localappdata/2K Games") / name, 2 << 20)
        require(hashlib.sha256(actual).hexdigest() == expected, "changed isolated input")
    require(sum(candidate == read["id"] for candidate, _ in catalog.values()) == 1,
            "no unique approved input")
    return summary, body, process[0], read


def pair(host_log, guest_log):
    directory = ROOT / "work" / "probe-sessions"
    for path in (host_log, guest_log):
        require(path.parent.parent.resolve(strict=True) == directory.resolve(strict=True) and
                re.fullmatch(r"[0-9]{8}-[0-9]{6}-[0-9]{3}", path.parent.name),
                "only local isolated probe sessions")
    return check_inputs(host_log, guest_log, approved_catalog(ROOT / "testdata"))


def check_inputs(host_log, guest_log, catalog):
    require(not host_log.samefile(guest_log), "one capture used twice")
    summary, host, pid, read = closed(host_log, catalog, True)
    _, guest, other_pid, other = closed(guest_log, catalog, False)
    # Anti-accident guard for these two local recordings, not authentication.
    require(pid != other_pid and read["ms"] != other["ms"], "reused recording")
    require(read["id"] == other["id"], "different test inputs")
    return summary, host, guest
