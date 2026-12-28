# Module 9 Exercise — Script 3: xor_string_decoder.py
#
# Brute-forces single-byte XOR over a program's data and reports the
# results that look like text rather than noise.
#
# This script demonstrates:
#   - PyGhidra scripting (Python 3 in Ghidra)
#   - Reading raw bytes from a program's memory blocks
#   - Scoring candidates, because brute force is mostly false positives
#   - A practical malware analysis technique (string deobfuscation)
#
# Needs PyGhidra: start Ghidra with support/pyghidraRun, not ghidraRun.
# When prompted, enter the minimum string length to search for.
#
# @category Module09
# @runtime PyGhidra

import re

# Rough weight for each byte, by how often it turns up in the strings
# programs contain. Anything not listed counts against the candidate.
WEIGHTS = {}
for chars, weight in (("etaoinsrhldcu", 1.0), ("mfpgwybvk ", 0.7),
                      ("ETAOINSRHLDCU", 0.5), ("xjqz0123456789", 0.4),
                      ("MFPGWYBVKXJQZ/._-:", 0.3), ("%{}=,\n", 0.1)):
    for c in chars:
        WEIGHTS[ord(c)] = weight
PENALTY = -1.0

# One 256-byte translation table per key, so XORing a chunk is a single call
XOR_TABLES = [bytes(b ^ key for b in range(256)) for key in range(256)]

# Average weight a run needs. Raise MIN_DECODED for fewer false positives,
# lower it to catch more. Bytes that already read as text clear a lower bar,
# so ordinary format strings don't come back as XOR findings.
MIN_DECODED = 0.55
MIN_PLAINTEXT = 0.2


def score(text):
    """Total weight of a candidate. Longer, wordier strings score higher."""
    return sum(WEIGHTS.get(b, PENALTY) for b in text)


def candidates(data, min_len):
    """Yield (score, offset, key, text) for every text-like decoding.

    Key 0 means "this was plain text all along". Without it, every ordinary
    string would be reported again as gibberish under some small key.
    """
    printable = re.compile(rb"[\x20-\x7e\n]{%d,}" % min_len)

    # Split on NUL first. Encoded strings usually keep a plain terminator,
    # and zero padding would otherwise decode to long runs of the key.
    for chunk in re.finditer(rb"[^\x00]{%d,}" % min_len, data):
        for key, table in enumerate(XOR_TABLES):
            decoded = chunk.group().translate(table)
            minimum = MIN_PLAINTEXT if key == 0 else MIN_DECODED
            for run in printable.finditer(decoded):
                text = run.group()
                total = score(text)
                if total / len(text) >= minimum:
                    yield total, chunk.start() + run.start(), key, text


def best_matches(data, min_len):
    """Keep one decoding per stretch of bytes: plain text, else best score."""
    taken = []
    ranked = sorted(candidates(data, min_len), key=lambda c: (c[2] != 0, -c[0]))
    for _, offset, key, text in ranked:
        end = offset + len(text)
        if any(offset < t_end and t_start < end for t_start, t_end in taken):
            continue  # something better already claimed these bytes
        taken.append((offset, end))
        if key != 0:
            yield offset, key, text


def main():
    min_len = askInt("XOR String Decoder", "Minimum decoded string length to report:")
    found = 0

    println("=== XOR String Decoder ===")
    for block in currentProgram.getMemory().getBlocks():
        monitor.checkCancelled()

        # Skip .bss (no bytes), code, unwind tables, and the overlay blocks
        # where Ghidra keeps ELF metadata that is never loaded.
        if (not block.isInitialized() or block.isExecute()
                or block.isOverlay() or block.getName().startswith(".eh_frame")):
            continue

        # getBytes returns a Java array of signed bytes (-128..127)
        data = bytes(b & 0xFF for b in getBytes(block.getStart(),
                                                int(block.getSize())))

        for offset, key, text in sorted(best_matches(data, min_len)):
            println('  %s  %s  key 0x%02x  "%s"' % (
                block.getName(), block.getStart().add(offset), key,
                text.decode("ascii").replace("\n", "\\n")))
            found += 1

    println("Found %d likely XOR-encoded string(s)." % found)


main()
