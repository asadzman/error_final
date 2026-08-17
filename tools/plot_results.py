import csv
import sys
from pathlib import Path


def fail(msg):
    print(f"error: {msg}", file=sys.stderr)
    return 1


def main():
    outdir = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("out")
    try:
        import matplotlib

        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        return fail("matplotlib missing. Install with: pip install matplotlib")

    plots = outdir / "plots"
    plots.mkdir(parents=True, exist_ok=True)

    results = list(csv.DictReader(open(outdir / "results.csv")))
    h2h = list(csv.DictReader(open(outdir / "checksum_vs_crc32.csv")))

    schemes, errors = [], []
    for r in results:
        if r["scheme"] not in schemes:
            schemes.append(r["scheme"])
        if r["error_type"] not in errors:
            errors.append(r["error_type"])

    # 1) Detection rate, grouped bars per error type
    fig, ax = plt.subplots(figsize=(10, 5.5))
    w = 0.8 / len(schemes)
    for i, s in enumerate(schemes):
        vals = [
            float(
                next(r for r in results if r["scheme"] == s and r["error_type"] == e)[
                    "detection_rate"
                ]
            )
            for e in errors
        ]
        ax.bar([x + i * w for x in range(len(errors))], vals, w, label=s)
    ax.set_xticks([x + w * (len(schemes) - 1) / 2 for x in range(len(errors))])
    ax.set_xticklabels(errors)
    ax.set_ylabel("detection rate (%)")
    ax.set_ylim(0, 105)
    ax.set_title("Detection rate by scheme and error type")
    ax.legend()
    ax.grid(axis="y", alpha=0.3)
    fig.tight_layout()
    fig.savefig(plots / "detection_rate.png", dpi=150)

    # 2) Head-to-head classification, stacked bars
    fig, ax = plt.subplots(figsize=(9, 5.5))
    cats = [
        ("both", "#2e7d32"),
        ("checksum_only", "#f9a825"),
        ("crc_only", "#1565c0"),
        ("neither", "#c62828"),
    ]
    bottom = [0] * len(h2h)
    for key, color in cats:
        vals = [int(r[key]) for r in h2h]
        ax.bar(
            [r["error_type"] for r in h2h], vals, bottom=bottom, label=key, color=color
        )
        bottom = [b + v for b, v in zip(bottom, vals)]
    ax.set_ylabel("trials")
    ax.set_title("Checksum vs CRC-32 on identical corrupted payloads")
    ax.legend()
    fig.tight_layout()
    fig.savefig(plots / "head2head.png", dpi=150)

    # 3) Timing per scheme (mean over error types), log scale
    fig, ax = plt.subplots(figsize=(9, 5.5))
    enc, chk = [], []
    for s in schemes:
        rows = [r for r in results if r["scheme"] == s]
        enc.append(sum(float(r["avg_encode_ns"]) for r in rows) / len(rows))
        chk.append(sum(float(r["avg_check_ns"]) for r in rows) / len(rows))
    x = range(len(schemes))
    ax.bar([i - 0.2 for i in x], enc, 0.4, label="encode (compute tail)")
    ax.bar([i + 0.2 for i in x], chk, 0.4, label="verify")
    ax.set_xticks(list(x))
    ax.set_xticklabels(schemes)
    ax.set_ylabel("ns (log scale)")
    ax.set_yscale("log")
    ax.set_title("Execution time per scheme")
    ax.legend()
    ax.grid(axis="y", alpha=0.3)
    fig.tight_layout()
    fig.savefig(plots / "timing.png", dpi=150)

    print(
        f"Saved: {plots / 'detection_rate.png'}, {plots / 'head2head.png'}, {plots / 'timing.png'}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
