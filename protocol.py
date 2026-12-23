"""Perception v0.1 packet prototype. Standard library only."""
import argparse
import json
import math
import struct
from pathlib import Path

SYNC = b"\xa5\x5a"
WHEEL_DETAIL = struct.Struct('<BBIHQBBQQfIII')
BODY = struct.Struct("<BBBBHI6fifHfH")


def crc16(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ (0x1021 if crc & 0x8000 else 0)) & 0xFFFF
    return crc


def frame(body):
    return SYNC + body + struct.pack("<H", crc16(body))


def data_packet(seq, timestamp, gyro=(0., 0., 0.), accel=(0., 0., 9.80665),
                ticks=0, speed=0., wheel_age=0, steering=0., steer_age=0, flags=0):
    if flags & ~0x7F:
        raise ValueError("Reserved flag must be zero")
    if not all(math.isfinite(x) for x in (*gyro, *accel, speed, steering)):
        raise ValueError("Non-finite sensor value")
    body = BODY.pack(1, 1, flags, 0, seq & 0xFFFF, timestamp & 0xFFFFFFFF,
                     *gyro, *accel, ticks, speed, wheel_age, steering, steer_age)
    return frame(body)


def sync_packet(timestamp):
    # Perception confirmed coverage: bytes 2 through 11.
    return frame(struct.pack("<BBQ", 2, 1, timestamp))


class TelemetryReceipts:
    """Feed ESP Decoder events in wire order from the process that owns the port.

    Return a receipt only for a complete, CRC-checked pair in a confirmed boot.
    Receipt indicates successful transport even when the sensor validity bits are 0.
    """
    def __init__(self):
        self.boot = None
        self.pending_sequence = None
        self.last_report_us = None

    def feed(self, event):
        kind = event['type']
        if kind == 'status':
            boot = event['boot'] if event['receipt_watchdog'] else None
            if self.boot != boot:
                self.boot = boot
                self.pending_sequence = None
                self.last_report_us = None
            return None
        if kind == 'data':
            if event['flags'] & 64 and self.last_report_us is not None:
                # First data packet from a boot whose status we may have missed.
                self.boot = None
                self.last_report_us = None
            self.pending_sequence = event['seq'] if self.boot is not None else None
            return None
        if kind != 'timing':
            return None
        sequence, self.pending_sequence = self.pending_sequence, None
        if sequence is None or event['seq'] != sequence:
            return None
        stamp = event['report_us']
        if self.last_report_us is not None and stamp <= self.last_report_us:
            if stamp < self.last_report_us:
                self.boot = None  # Wait for boot status after a clock reversal.
                self.last_report_us = None
            return None
        self.last_report_us = stamp
        return frame(struct.pack('<BBIHQ', 0x12, 1, self.boot, sequence, stamp))


def timing_packet(seq,report_us,imu_us,wheel_us,steering_us,present=0,diagnostics=0,version=1):
    if present & ~7: raise ValueError('Reserved presence flags')
    if version not in (1,2) or diagnostics & ~7 or (version==1 and diagnostics):
        raise ValueError('Unsupported timing diagnostics/version')
    return frame(struct.pack('<BBHBB4Q',3,version,seq&0xffff,present,diagnostics,
                             report_us,imu_us,wheel_us,steering_us))


class Decoder:
    def __init__(self):
        self.buffer = bytearray()
        self.crc_errors = 0
        self.header_errors = 0

    def feed(self, chunk):
        self.buffer.extend(chunk)
        result = []
        while True:
            start = self.buffer.find(SYNC)
            if start < 0:
                self.buffer[:] = self.buffer[-1:] if self.buffer[-1:] == b"\xa5" else b""
                break
            del self.buffer[:start]
            if len(self.buffer) < 4:
                break
            kind, version = self.buffer[2:4]
            if kind not in (1, 2, 3, 4, 0x11, 0x14) or (version != 1 and not (kind==3 and version==2)):
                self.header_errors += 1
                del self.buffer[0]
                continue
            size = {1:54,2:14,3:42,4:54,0x11:64,0x14:128}[kind]
            if len(self.buffer) < size:
                break
            packet = bytes(self.buffer[:size])
            if crc16(packet[2:-2]) != struct.unpack("<H", packet[-2:])[0]:
                self.crc_errors += 1
                del self.buffer[0]
                continue
            del self.buffer[:size]
            if kind == 0x14:
                from integrated_link import decode_diagnostic
                try:
                    result.append(decode_diagnostic(packet))
                except ValueError:
                    self.header_errors += 1
                continue
            if kind == 4:
                _,_,boot,seq,report,flags,reserved,start,end,speed,errors,gaps,ambiguous=WHEEL_DETAIL.unpack(packet[2:-2])
                if (reserved or flags not in (0,1,2) or not math.isfinite(speed) or
                    (flags==1 and not (0<start<end<=report and 2000<=end-start<3000 and report-end<25000)) or
                    (flags!=1 and (start or end or speed))):
                    self.header_errors+=1
                    continue
                result.append(dict(type='wheel_detail',boot=boot,seq=seq,report_us=report,
                    segment_present=bool(flags&1),suspect=bool(flags&2),start_us=start,
                    end_us=end,speed_mps=speed,read_errors=errors,timing_gaps=gaps,ambiguous_gaps=ambiguous))
                continue
            if kind == 0x11:
                from control_link import status
                try: result.append(dict(type='status',**status(packet)))
                except ValueError: self.header_errors+=1
                continue
            if kind == 3:
                _,_,seq,present,reserved,*times=struct.unpack('<BBHBB4Q',packet[2:-2])
                if (reserved if version==1 else reserved&~7) or present&~7:
                    self.header_errors+=1
                    continue
                result.append(dict(type='timing',seq=seq,present=present,version=version,diagnostics=reserved,
                    **dict(zip(('report_us','imu_us','wheel_us','steering_us'),times))))
                continue
            if kind == 2:
                result.append({"type": "sync", "t_esp_us": struct.unpack_from("<Q", packet, 4)[0]})
                continue
            v = BODY.unpack(packet[2:-2])
            if v[3] != 0 or v[2] & 0x80:
                self.header_errors += 1
                continue
            result.append(dict(type="data", flags=v[2], seq=v[4], t_imu_us=v[5],
                               gyro=v[6:9], accel=v[9:12], enc_ticks=v[12],
                               wheel_speed=v[13], wheel_age_us=v[14],
                               steering=v[15], steer_age_us=v[16]))
        return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("generate", "decode"))
    parser.add_argument("path", type=Path)
    args = parser.parse_args()
    if args.action == "generate":
        packets = [sync_packet(0)]
        packets += [data_packet(i, i * 10000, flags=64 if i == 0 else 0) for i in range(100)]
        args.path.write_bytes(b"".join(packets))
        print("Wrote 100 SIMULATED data packets and one provisional sync frame.")
    else:
        decoder = Decoder()
        with args.path.open("rb") as capture:
            while chunk := capture.read(4096):
                for record in decoder.feed(chunk):
                    print(json.dumps(record))
        print(json.dumps(dict(crc_errors=decoder.crc_errors,
                              header_errors=decoder.header_errors,
                              trailing_bytes=len(decoder.buffer))))


if __name__ == "__main__":
    main()
