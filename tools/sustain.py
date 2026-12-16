"""Find a repeatable low-loss payload rate on a connected RangePair base."""
import argparse
import json
import re
import time


def passes(row):
    sent, rx = int(row["sent"]), int(row["received"])
    return 0 < rx <= sent and (sent - rx) * 1000 < sent


def speed(row):
    return float(row["goodput"].removesuffix("kbps"))


def measure(port, seconds, policy, wifi):
    port.reset_input_buffer()
    suffix = " " + str(policy) if wifi else ""
    port.write(f"test {seconds} 230{suffix}\n".encode())
    end = time.monotonic() + seconds + 9
    result = {}
    while time.monotonic() < end:
        line = port.readline().decode(errors="replace").strip()
        if line.startswith(("ERROR", "Guru", "Backtrace", "abort", "assert failed")):
            raise RuntimeError(line[:160])
        if not line.startswith(("DIAG ", "RESULT ")):
            continue
        result.update(re.findall(r"(\w+)=([^ ]+)", line))
        if line.startswith("RESULT "):
            if ("stopped" in line or result.get("payload") != "230B"
                    or float(result["time"][:-1]) < seconds - 0.002
                    or (result["mode"] == "wifi") != wifi
                    or (wifi and "peak" not in result)):
                raise RuntimeError("Incomplete run or link changed")
            result.update(policy=policy, passes=passes(result))
            return result
    raise TimeoutError("Missing receiver report")


def search(run, wifi, seconds=20):
    """Confirm unbounded adaptive first, then search lower ceilings on loss.

    Each candidate must pass every confirmation. Probe runs never qualify.
    The measured rate is used because a ceiling can exceed hardware capacity.
    """
    policy = "auto" if wifi else "mac"
    for attempt in range(4):
        confirmed = []
        for i in range(2 if wifi else 1):
            row = run(seconds, policy, "confirm")
            if not passes(row):
                break
            confirmed.append(row)
        else:
            return confirmed
        if not wifi or attempt == 3:
            break
        high = int(speed(row))
        if policy != "auto":
            high = min(high, policy - 1)
        low = 0
        for _ in range(4):
            if high - low <= 25:
                break
            mid = (low + high) // 2
            if passes(run(5, mid, "probe")):
                low = mid
            else:
                high = mid
        if low < 12:
            break
        policy = int(low * 0.9)
    return []


def main():
    import serial
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    parser.add_argument("--seconds", type=int, default=20, metavar="10..60")
    parser.add_argument("--ceiling", type=int, metavar="KBPS",
                        help="Verify a specific adaptive Wi-Fi ceiling twice instead of searching")
    args = parser.parse_args()
    if not 10 <= args.seconds <= 60 or (args.ceiling is not None and not 10 <= args.ceiling <= 10000):
        parser.error("Use 10 to 60 seconds and 10 to 10000 kb/s")
    port = serial.Serial(baudrate=115200, timeout=0.25)
    port.dtr = port.rts = False
    port.port = args.port
    port.open()
    with port:
        def state():
            port.reset_input_buffer()
            port.write(b"rpstate\n")
            end = time.monotonic() + 5
            while time.monotonic() < end:
                line = port.readline()
                if line.startswith(b"RP {"):
                    return json.loads(line[3:])
            raise RuntimeError("No status. Use the N16R8 base USB serial port.")

        s = state()
        if (not s.get("isBase") or s.get("rev", 0) < 635 or s.get("roverRev", 0) < 635
                or any(s.get(k) for k in ("busy", "logging", "roverWalk", "ota", "pending", "correcting"))
                or s["age"] > 4000):
            raise RuntimeError("Requires an idle, connected v6.35+ base and rover with RTCM off.")
        wifi = bool(s["wifiLink"])
        if args.ceiling is not None and not wifi:
            parser.error("--ceiling requires direct Wi-Fi")

        def run(seconds, policy, phase):
            if s["tunnel"] or s["routeFlags"] & 1:
                port.write(b"tunnel pause\n")
            time.sleep(1)
            current = state()
            if (current["tunnel"] or bool(current["wifiLink"]) != wifi
                    or any(current.get(k) for k in ("logging", "roverWalk", "ota", "correcting"))
                    or any(current[k] != s[k] for k in ("ch", "power", "mode", "wifiMax", "boot", "baseBoot"))):
                raise RuntimeError("Link changed or tunnel did not pause")
            row = measure(port, seconds, policy, wifi)
            print(json.dumps(dict(row, phase=phase)), flush=True)
            return row

        try:
            if args.ceiling is not None:
                confirmed = [run(args.seconds, args.ceiling, "confirm") for _ in range(2)]
                if not all(map(passes, confirmed)):
                    confirmed = []
            else:
                confirmed = search(run, wifi, args.seconds)
            if not confirmed:
                raise SystemExit("No rate confirmed below 0.1% loss")
            print(json.dumps({"confirmed_min_kbps": min(map(speed, confirmed)),
                              "policy": confirmed[0]["policy"]}))
        except KeyboardInterrupt:
            port.write(b"x\n")
            raise
        finally:
            if s["tunnel"]:
                port.write(b"tunnel resume\n")
                deadline = time.monotonic() + 18
                while time.monotonic() < deadline:
                    time.sleep(0.5)
                    if state()["tunnel"]:
                        break
                else:
                    raise RuntimeError("Check base routing. Tunnel resume was not confirmed.")
            elif s["routeFlags"] & 2:
                port.write(b"tunnel pause\n")


if __name__ == "__main__":
    main()
