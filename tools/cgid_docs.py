#!/usr/bin/env python3
"""Split CGID files into their back-to-back documents and summarise them.

The engine's writer can leave two complete documents in one leaf (a cell
generated twice). This helper reads every document in a file, so each copy can
be compared on its own. Usage:

    cgid_docs.py [-v] FILE...            per-document counts (-v: per grass type)
    cgid_docs.py --split FILE OUTDIR     write FILE's documents as OUTDIR/<leaf>.<n>
"""
import struct
import sys
from pathlib import Path


def read_document(data, offset):
    """Return (end_offset, summary) for the document starting at offset."""
    start = offset
    (type_count,) = struct.unpack_from("<I", data, offset)
    offset += 4
    types = []
    for _ in range(type_count):
        (path_len,) = struct.unpack_from("<I", data, offset)
        offset += 4
        path = data[offset:offset + path_len - 1].decode("latin-1")
        offset += path_len
        wave, form_id, uniform, fit, vertex, patch_count = struct.unpack_from("<fIBBBI", data, offset)
        offset += 4 + 4 + 3 + 4
        instances = 0
        for _ in range(patch_count):
            offset += 24  # center, half extents
            aux, count, stride = struct.unpack_from("<III", data, offset)
            offset += 12
            offset += count * stride * 2
            instances += count
        types.append({"model": path, "form_id": form_id, "patches": patch_count, "instances": instances})
    if offset > len(data):
        raise ValueError(f"document at {start} overruns the file")
    return offset, types


def documents(data):
    offset = 0
    docs = []
    while offset < len(data):
        end, types = read_document(data, offset)
        docs.append((offset, end, types))
        offset = end
    return docs


def main(argv):
    if len(argv) == 4 and argv[1] == "--split":
        data = Path(argv[2]).read_bytes()
        out = Path(argv[3])
        out.mkdir(parents=True, exist_ok=True)
        for index, (start, end, _) in enumerate(documents(data)):
            (out / f"{Path(argv[2]).name}.{index}").write_bytes(data[start:end])
        return 0
    verbose = len(argv) > 1 and argv[1] == "-v"
    for name in argv[2:] if verbose else argv[1:]:
        data = Path(name).read_bytes()
        docs = documents(data)
        for index, (start, end, types) in enumerate(docs):
            total = sum(t["instances"] for t in types)
            print(f"{Path(name).name}\tdoc{index}\tbytes={end - start}\ttypes={len(types)}\tinstances={total}")
            if verbose:
                for t in types:
                    print(f"\t\t{t['form_id']:08X}\tpatches={t['patches']}\tinstances={t['instances']}\t{t['model']}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
