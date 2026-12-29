"""Check six alternating rounds from NativeMetal ml_order.mm (-DNM_HVX_BENCH)."""
from pathlib import Path
import re
from statistics import median
import sys

SHAPES = "17x31x13 64x64x256 68x128x320 128x128x128 128x192x256 256x256x256 256x512x512 512x512x512".split()


def check(path):
    chunks = re.split(r"^TRIAL (\w+)\n", Path(path).read_text(), flags=re.M)
    names = chunks[1::2]
    variants = ["w1", "w4", "p4"] if "w4" in names else ["w1", "p4cap"]
    if names != (variants + variants[::-1]) * 3:
        raise ValueError("missing or out-of-order trials")
    times = {v: {k: [] for k in SHAPES} for v in variants}
    for name, body in zip(names, chunks[2::2]):
        workers = 1 if name == "w1" else 4
        stats = f"htp_dispatches=27 fallback_dispatches=0 htp_arch=73 htp_workers={workers} "
        if stats not in body or body.count("ALL_ML_PROBE_PASS") != 1 or "FAIL" in body:
            raise ValueError(f"invalid device execution in {name}")
        rows = re.findall(r"^matmul_([0-9x]+)=PASS max_err=([0-9.]+) med_us=([0-9.]+)$", body, re.M)
        if [r[0] for r in rows] != SHAPES:
            raise ValueError(f"incomplete results in {name}")
        for shape, error, duration in rows:
            if float(error) > 0.000001 or float(duration) <= 0:
                raise ValueError(f"invalid measurement in {name} {shape}")
            times[name][shape].append(float(duration))
    print(path, len(names) * 27, "HTP dispatches, median us", *variants)
    for shape in SHAPES[1:]:  # first dispatch includes cold startup
        values = [median(times[v][shape]) for v in variants]
        print(shape, *values, f"{values[0]/values[-1]:.2f}x")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("usage: check-panel-results.py target.log [...]")
    for filename in sys.argv[1:]:
        check(filename)
