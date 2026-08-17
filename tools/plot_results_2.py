"""
Render professional, report-ready graphs from benchmark CSVs.
Usage: python3 tools/plot_results.py [outdir]
"""

import csv
import sys
from pathlib import Path

import numpy as np


def fail(msg):
    print(f"error: {msg}", file=sys.stderr)
    return 1


def main():
    outdir = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("out")
    try:
        import matplotlib

        matplotlib.use("Agg")
        import matplotlib.pyplot as plt

        # Use a clean, modern style if available
        try:
            plt.style.use("seaborn-v0_8-whitegrid")
        except OSError:
            plt.style.use("default")
    except ImportError:
        return fail("matplotlib missing. Install with: pip install matplotlib")

    plots = outdir / "plots"
    plots.mkdir(parents=True, exist_ok=True)

    # Read CSVs
    results = list(csv.DictReader(open(outdir / "results.csv")))
    h2h = list(csv.DictReader(open(outdir / "checksum_vs_crc32.csv")))

    schemes = list(dict.fromkeys(r["scheme"] for r in results))
    errors = list(dict.fromkeys(r["error_type"] for r in results))

    # Professional, colorblind-friendly palette
    colors = {
        "checksum": "#E69F00",  # Orange
        "crc8": "#56B4E9",  # Light Blue
        "crc10": "#009E73",  # Green
        "crc16": "#F0E442",  # Yellow
        "crc32": "#0072B2",  # Dark Blue
    }

    # =========================================================================
    # PLOT 1: Missed Errors (The "Discrepancy" Plot)
    # =========================================================================
    # Instead of plotting 99% vs 100%, we plot the absolute number of failures.
    # This makes Checksum's blindspots visually obvious compared to CRC's perfection.
    fig, ax = plt.subplots(figsize=(11, 6))
    x = np.arange(len(errors))
    width = 0.8 / len(schemes)

    for i, s in enumerate(schemes):
        missed = []
        for e in errors:
            row = next(r for r in results if r["scheme"] == s and r["error_type"] == e)
            m = int(row["trials"]) - int(row["detected"])
            missed.append(m)

        bars = ax.bar(
            x + i * width - 0.4 + width / 2,
            missed,
            width,
            label=s.upper(),
            color=colors.get(s, "#333333"),
            edgecolor="white",
            linewidth=0.5,
        )

        # Add value labels on top of bars if missed > 0
        for bar in bars:
            height = bar.get_height()
            if height > 0:
                ax.annotate(
                    f"{int(height)}",
                    xy=(bar.get_x() + bar.get_width() / 2, height),
                    xytext=(0, 3),
                    textcoords="offset points",
                    ha="center",
                    va="bottom",
                    fontsize=9,
                    fontweight="bold",
                    color="#333",
                )

    ax.set_xticks(x)
    ax.set_xticklabels([e.replace("_", " ").title() for e in errors], fontsize=12)
    ax.set_ylabel(
        "Number of Missed Errors (Undetected)", fontsize=12, fontweight="bold"
    )
    ax.set_title(
        "Error Detection Failures: Checksum vs CRC Schemes",
        fontsize=14,
        fontweight="bold",
        pad=15,
    )
    ax.legend(title="Scheme", bbox_to_anchor=(1.02, 1), loc="upper left")
    ax.set_ylim(bottom=0)
    ax.axhline(0, color="black", linewidth=0.8)
    fig.tight_layout()
    fig.savefig(plots / "missed_errors.png", dpi=300, bbox_inches="tight")
    plt.close(fig)

    # =========================================================================
    # PLOT 2: Head-to-Head (Checksum vs CRC-32)
    # =========================================================================
    fig, ax = plt.subplots(figsize=(10, 6))
    categories = ["both", "checksum_only", "crc_only", "neither"]
    cat_labels = ["Both Detected", "Checksum Only", "CRC-32 Only", "Neither Detected"]
    cat_colors = [
        "#2ca02c",
        "#ff7f0e",
        "#1f77b4",
        "#d62728",
    ]  # Green, Orange, Blue, Red

    x = np.arange(len(h2h))
    width = 0.6
    bottom = np.zeros(len(h2h))

    for i, (cat, label, color) in enumerate(zip(categories, cat_labels, cat_colors)):
        vals = [int(r[cat]) for r in h2h]
        bars = ax.bar(
            x,
            vals,
            width,
            bottom=bottom,
            label=label,
            color=color,
            edgecolor="white",
            linewidth=0.5,
        )

        # Add text inside bars (Count + Percentage)
        for j, (bar, val) in enumerate(zip(bars, vals)):
            height = bar.get_height()
            if val > 0:
                total_trials = int(h2h[j]["trials"])
                pct = (val / total_trials) * 100
                text = f"{val}\n({pct:.1f}%)" if height > 40 else f"{val}"
                ax.text(
                    bar.get_x() + bar.get_width() / 2,
                    bottom[j] + height / 2,
                    text,
                    ha="center",
                    va="center",
                    fontsize=9,
                    fontweight="bold",
                    color="white",
                )
        bottom += vals

    ax.set_xticks(x)
    ax.set_xticklabels(
        [r["error_type"].replace("_", " ").title() for r in h2h], fontsize=12
    )
    ax.set_ylabel("Number of Trials", fontsize=12, fontweight="bold")
    ax.set_title(
        "Head-to-Head: Checksum vs CRC-32 on Identical Corrupted Payloads",
        fontsize=14,
        fontweight="bold",
        pad=15,
    )
    ax.legend(title="Outcome", bbox_to_anchor=(1.02, 1), loc="upper left")
    ax.set_ylim(bottom=0)
    fig.tight_layout()
    fig.savefig(plots / "head2head.png", dpi=300, bbox_inches="tight")
    plt.close(fig)

    # =========================================================================
    # PLOT 3: Execution Time
    # =========================================================================
    fig, ax = plt.subplots(figsize=(10, 6))
    enc_times = []
    chk_times = []
    for s in schemes:
        rows = [r for r in results if r["scheme"] == s]
        # Convert ns to microseconds (µs) for readability
        enc = sum(float(r["avg_encode_ns"]) for r in rows) / len(rows) / 1000.0
        chk = sum(float(r["avg_check_ns"]) for r in rows) / len(rows) / 1000.0
        enc_times.append(enc)
        chk_times.append(chk)

    x = np.arange(len(schemes))
    width = 0.35

    bars1 = ax.bar(
        x - width / 2,
        enc_times,
        width,
        label="Encode (Compute Tail)",
        color="#4C72B0",
        edgecolor="white",
    )
    bars2 = ax.bar(
        x + width / 2,
        chk_times,
        width,
        label="Verify (Check Codeword)",
        color="#DD8452",
        edgecolor="white",
    )

    # Add value labels
    for bar in bars1:
        height = bar.get_height()
        ax.annotate(
            f"{height:.2f}",
            xy=(bar.get_x() + bar.get_width() / 2, height),
            xytext=(0, 3),
            textcoords="offset points",
            ha="center",
            va="bottom",
            fontsize=10,
        )
    for bar in bars2:
        height = bar.get_height()
        ax.annotate(
            f"{height:.2f}",
            xy=(bar.get_x() + bar.get_width() / 2, height),
            xytext=(0, 3),
            textcoords="offset points",
            ha="center",
            va="bottom",
            fontsize=10,
        )

    ax.set_xticks(x)
    ax.set_xticklabels([s.upper() for s in schemes], fontsize=12)
    ax.set_ylabel("Average Time (µs)", fontsize=12, fontweight="bold")
    ax.set_title(
        "Execution Time: Encode vs Verify per Scheme",
        fontsize=14,
        fontweight="bold",
        pad=15,
    )
    ax.legend()
    ax.set_ylim(bottom=0)
    ax.axhline(0, color="black", linewidth=0.8)
    fig.tight_layout()
    fig.savefig(plots / "timing.png", dpi=300, bbox_inches="tight")
    plt.close(fig)

    print(f"Saved high-res plots to: {plots}/")
    print("  - missed_errors.png  (Highlights Checksum blindspots)")
    print("  - head2head.png      (Head-to-head comparison)")
    print("  - timing.png        (Execution time in µs)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
