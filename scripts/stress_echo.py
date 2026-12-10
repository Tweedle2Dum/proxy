#!/usr/bin/env python3
"""Stress test for the echo servers.

usage: stress_echo.py [clients] [messages_per_client] [message_size] [port]
"""
import asyncio
import sys
import time

CLIENTS = int(sys.argv[1]) if len(sys.argv) > 1 else 500
MESSAGES = int(sys.argv[2]) if len(sys.argv) > 2 else 100
SIZE = int(sys.argv[3]) if len(sys.argv) > 3 else 64
PORT = int(sys.argv[4]) if len(sys.argv) > 4 else 9000
HOST = "127.0.0.1"


async def client(i, stats):
    try:
        reader, writer = await asyncio.wait_for(asyncio.open_connection(HOST, PORT), timeout=10)
    except (OSError, asyncio.TimeoutError):
        stats["connect_errors"] += 1
        return

    payload = bytes([i % 256]) * SIZE  # each client sends a different byte pattern
    try:
        for _ in range(MESSAGES):
            writer.write(payload)
            await writer.drain()
            echoed = await asyncio.wait_for(reader.readexactly(SIZE), timeout=10)
            if echoed != payload:
                stats["mismatches"] += 1
                return
            stats["messages"] += 1
    except asyncio.TimeoutError:
        stats["timeouts"] += 1
    except (OSError, asyncio.IncompleteReadError):
        stats["errors"] += 1
    finally:
        writer.close()
        try:
            await writer.wait_closed()
        except OSError:
            pass


async def main():
    stats = dict(messages=0, mismatches=0, timeouts=0, errors=0, connect_errors=0)
    print(f"{CLIENTS} clients x {MESSAGES} messages x {SIZE} bytes -> {HOST}:{PORT}")

    start = time.perf_counter()
    await asyncio.gather(*(client(i, stats) for i in range(CLIENTS)))
    elapsed = time.perf_counter() - start

    expected = CLIENTS * MESSAGES
    print(f"done in {elapsed:.2f}s")
    print(f"  echoed ok:      {stats['messages']} / {expected}")
    print(f"  messages/sec:   {stats['messages'] / elapsed:,.0f}")
    print(f"  mismatches:     {stats['mismatches']}")
    print(f"  timeouts:       {stats['timeouts']}")
    print(f"  errors:         {stats['errors']}")
    print(f"  connect errors: {stats['connect_errors']}")
    if stats["messages"] != expected:
        sys.exit(1)


asyncio.run(main())
