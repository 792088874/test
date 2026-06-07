#!/usr/bin/env python3
"""
UDP test data sender for CTSimulation.
Sends simulated binary protocol packets to the backend.
"""
import socket
import struct
import time
import random
import math

SYNC_WORD = 0xAA55AA55
PROTOCOL_VERSION = 0x0100

def crc16(data: bytes) -> int:
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = (crc << 1) ^ 0x1021
            else:
                crc <<= 1
    return crc & 0xFFFF

def make_packet(pkt_type: int, payload: bytes, seq: int) -> bytes:
    ts = int(time.time())
    header = struct.pack('<IHHII', SYNC_WORD, PROTOCOL_VERSION, pkt_type, seq, ts)
    hdr_len = len(header)
    pkt = header + struct.pack('<H', len(payload))
    pkt += struct.pack('<H', 0) + payload  # checksum placeholder

    # Calculate checksum over everything
    ck = crc16(pkt)
    pkt = header + struct.pack('<H', len(payload)) + struct.pack('<H', ck) + payload
    return pkt

def make_position(lat: float, lon: float, alt: float, speed: float, heading: float) -> bytes:
    return struct.pack('<ddddfB', lat, lon, alt, speed, heading, 3)

def make_status(device_id: int, temp: float, voltage: float) -> bytes:
    payload = struct.pack('<IBffI', device_id, 1, temp, voltage, 0)
    # Add extra metrics
    payload += struct.pack('<H', len("signal")) + b"signal" + struct.pack('<f', random.uniform(-80, -30))
    return payload

def main():
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    target = ('127.0.0.1', 9500)
    seq = 0

    print(f"Sending test data to {target[0]}:{target[1]}")
    print("Press Ctrl+C to stop\n")

    # Beijing area center
    lat, lon = 39.9042, 116.4074

    while True:
        seq += 1

        if seq % 5 == 0:
            # Status packet
            payload = make_status(0x1001, random.uniform(35, 45), random.uniform(11.5, 12.8))
            pkt = make_packet(0x0003, payload, seq)
            pkt_type = "STATUS"
        elif seq % 3 == 0:
            # Heartbeat
            pkt = make_packet(0x0001, b'', seq)
            pkt_type = "HEARTBEAT"
        else:
            # Position - simulate circular movement
            angle = time.time() * 0.02
            radius = 0.01
            cur_lat = lat + math.sin(angle) * radius
            cur_lon = lon + math.cos(angle) * radius
            speed = random.uniform(5, 25)
            heading = math.degrees(angle) % 360
            payload = make_position(cur_lat, cur_lon, random.uniform(20, 100), speed, heading)
            pkt = make_packet(0x0002, payload, seq)
            pkt_type = "POSITION"

        sock.sendto(pkt, target)
        print(f"[{seq:6d}] {pkt_type:12s} -> {len(pkt)} bytes")
        time.sleep(0.1)

if __name__ == '__main__':
    try:
        main()
    except KeyboardInterrupt:
        print("\nStopped.")
