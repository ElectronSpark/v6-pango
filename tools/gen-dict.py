#!/usr/bin/env python3
"""Build a Pango trie dictionary file from cjdict.txt."""

import struct
import sys

sys.setrecursionlimit(10000)


class TrieNode:
    def __init__(self):
        self.freq = 0
        self.children = {}  # byte (int) -> (remaining_edge: bytes, child: TrieNode)


def insert(root, word_bytes, freq):
    node = root
    pos = 0
    while pos < len(word_bytes):
        b = word_bytes[pos]
        if b not in node.children:
            child = TrieNode()
            child.freq = freq
            node.children[b] = (word_bytes[pos + 1 :], child)
            return
        edge_rest, child = node.children[b]
        remaining = word_bytes[pos + 1 :]
        common = 0
        while (
            common < len(edge_rest)
            and common < len(remaining)
            and edge_rest[common] == remaining[common]
        ):
            common += 1
        if common == len(edge_rest):
            pos += 1 + common
            node = child
            continue
        # Split edge
        mid = TrieNode()
        mid.children[edge_rest[common]] = (edge_rest[common + 1 :], child)
        node.children[b] = (edge_rest[:common], mid)
        if common == len(remaining):
            mid.freq = freq
        else:
            leaf = TrieNode()
            leaf.freq = freq
            mid.children[remaining[common]] = (remaining[common + 1 :], leaf)
        return
    node.freq = freq


def compute_sizes(node, key_len):
    """Compute subtree sizes bottom-up."""
    for b in node.children:
        er, ch = node.children[b]
        compute_sizes(ch, len(er))
    n = len(node.children)
    node._self_size = 3 + key_len + n * 4
    node._sts = node._self_size + sum(ch._sts for _, ch in node.children.values())


def serialize(buf, node, key_bytes, offset):
    n = len(node.children)
    key_len = len(key_bytes)
    struct.pack_into("!BBB", buf, offset, key_len, n, node.freq)
    buf[offset + 3 : offset + 3 + key_len] = key_bytes
    entries_start = offset + 3 + key_len
    child_offset = offset + node._self_size
    for i, b in enumerate(sorted(node.children)):
        er, ch = node.children[b]
        eo = entries_start + i * 4
        buf[eo] = b
        buf[eo + 1] = (child_offset >> 16) & 0xFF
        buf[eo + 2] = (child_offset >> 8) & 0xFF
        buf[eo + 3] = child_offset & 0xFF
        serialize(buf, ch, er, child_offset)
        child_offset += ch._sts


def main():
    dict_path = sys.argv[1] if len(sys.argv) > 1 else "cjdict.txt"
    out_path = sys.argv[2] if len(sys.argv) > 2 else "cjdict.pangodict"

    root = TrieNode()
    count = 0
    with open(dict_path, "r", encoding="utf-8-sig") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split("\t")
            if len(parts) != 2:
                continue
            word = parts[0].strip()
            freq = int(parts[1].strip())
            freq = min(freq, 254)
            if not word:
                continue
            if freq <= 0:
                freq = 1
            insert(root, word.encode("utf-8"), freq)
            count += 1

    compute_sizes(root, 0)
    payload_size = root._sts

    if payload_size > 0xFFFFFF:
        print(
            f"Error: payload {payload_size} bytes exceeds uint24 offset limit (16MB)",
            file=sys.stderr,
        )
        sys.exit(1)

    buf = bytearray(payload_size)
    serialize(buf, root, b"", 0)

    with open(out_path, "wb") as f:
        f.write(b"PANGODICT")
        f.write(bytes([0, 0, 1]))
        f.write(struct.pack("!I", payload_size))
        f.write(buf)

    print(f"Loaded {count} words")
    print(f"Output: {out_path} ({payload_size + 16} bytes)")


if __name__ == "__main__":
    main()
