# Module 9 Exercise — Script 3: xor_string_decoder.py
#
# Searches for XOR-encoded strings in a binary. Tries every
# single-byte XOR key (0x01-0xFF) against byte sequences in
# the binary's data sections, printing any that decode to
# printable ASCII.
#
# This script demonstrates:
#   - PyGhidra scripting (Python 3 in Ghidra)
#   - Reading raw bytes from a program's memory
#   - Working with memory blocks and address ranges
#   - A practical malware analysis technique (string deobfuscation)
#
# To use: Run in Ghidra's Script Manager.
# When prompted, enter the minimum string length to search for.
#
# @category Module09
# @runtime PyGhidra

MIN_PRINTABLE = 0x20  # space
MAX_PRINTABLE = 0x7E  # tilde


def is_printable(b):
    """Check if a byte value is printable ASCII."""
    return MIN_PRINTABLE <= b <= MAX_PRINTABLE


def try_xor_decode(data, key):
    """XOR each byte with key and return the decoded bytes."""
    return bytes([b ^ key for b in data])


def find_printable_run(decoded):
    """Find the longest run of printable ASCII in decoded bytes.
    Returns (start_offset, length) of the longest run."""
    best_start = 0
    best_len = 0
    cur_start = 0
    cur_len = 0

    for i, b in enumerate(decoded):
        if is_printable(b) or b == 0:  # allow null terminator
            if cur_len == 0:
                cur_start = i
            cur_len += 1
        else:
            if cur_len > best_len:
                best_start = cur_start
                best_len = cur_len
            cur_len = 0

    if cur_len > best_len:
        best_start = cur_start
        best_len = cur_len

    return best_start, best_len


def main():
    min_len = askInt("XOR String Decoder", "Minimum decoded string length to report:")

    results = []

    # Iterate over all memory blocks
    memory = currentProgram.getMemory()
    blocks = memory.getBlocks()

    for block in blocks:
        # Skip non-initialized blocks
        if not block.isInitialized():
            continue

        block_name = block.getName()
        block_start = block.getStart()
        block_size = block.getSize()

        # Skip very large blocks to keep runtime reasonable
        if block_size > 1024 * 1024:
            println("Skipping large block %s (%d bytes)" % (block_name, block_size))
            continue

        # Read the entire block
        data = bytearray(block_size)
        memory.getBytes(block_start, data)

        # Try each XOR key
        for key in range(0x01, 0x100):
            if monitor.isCancelled():
                return

            decoded = try_xor_decode(data, key)
            start, length = find_printable_run(decoded)

            if length >= min_len:
                # Extract the printable string (stop at null or end)
                s = ""
                for i in range(start, start + length):
                    if decoded[i] == 0:
                        break
                    s += chr(decoded[i])

                if len(s) >= min_len:
                    addr = block_start.add(start)
                    results.append((addr, key, s))

    # Print results
    println("")
    println("=== XOR String Decoder Results ===")
    println("Checked keys 0x01 - 0xFF, minimum length %d" % min_len)
    println("")

    if not results:
        println("No XOR-encoded strings found.")
        return

    # Deduplicate by address (keep lowest key)
    seen = set()
    for addr, key, s in results:
        entry = (str(addr), s)
        if entry not in seen:
            seen.add(entry)
            println('  Address: %s  Key: 0x%02x  Decoded: "%s"' % (addr, key, s))

    println("")
    println("Found %d potential XOR-encoded string(s)." % len(seen))


main()
