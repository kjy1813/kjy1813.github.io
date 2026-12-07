#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# dependencies = ["duckdb", "numpy"]
# ///

# ─── How to run ───
# 1. Install uv (if not installed):
#      curl -LsSf https://astral.sh/uv/install.sh | sh
# 2. Run from the project root:
#      uv run reports/m1_scheduler_followup_analysis.py
# 3. Or make executable and run:
#      chmod +x reports/m1_scheduler_followup_analysis.py && ./reports/m1_scheduler_followup_analysis.py
# ──────────────────

from __future__ import annotations

from pathlib import Path
import sys

import duckdb
import numpy as np


def main() -> int:
    """Summarize the pre-registered 320-row M1 scheduler follow-up."""
    csv_path = Path(__file__).resolve().with_name(
        "m1_scheduler_matrix_followup_raw_2026-12-07.csv"
    )
    csv_sql_path = str(csv_path).replace("'", "''")
    source = f"read_csv('{csv_sql_path}', header=true)"
    connection = duckdb.connect()
    try:
        observations = connection.execute(
            f"SELECT repetition, low_m, low_n, low_k, release_delay_us, policy, "
            f"hp_release_us, hp_complete_us, hp_response_us "
            f"FROM {source} ORDER BY low_m, release_delay_us, repetition, policy"
        ).fetchall()
        unique_keys = len({tuple(row[:6]) for row in observations})
        formula_mismatches = sum(
            response != complete - release
            for _, _, _, _, _, _, release, complete, response in observations
        )
        summaries = connection.execute(
            f"""
            SELECT low_m, low_n, low_k, release_delay_us, policy,
                   count(*) AS n,
                   median(hp_response_us) AS hp_median_us,
                   quantile_cont(hp_response_us, 0.25) AS hp_q25_us,
                   quantile_cont(hp_response_us, 0.75) AS hp_q75_us,
                   min(hp_response_us) AS hp_min_us,
                   max(hp_response_us) AS hp_max_us,
                   sum(CASE WHEN hp_complete_us < lp_complete_observed_us
                            THEN 1 ELSE 0 END) AS hp_before_lp,
                   median(lp_complete_observed_us) AS lp_complete_median_us,
                   median(gpu_stream_span_ms) AS stream_span_median_ms
            FROM {source}
            GROUP BY low_m, low_n, low_k, release_delay_us, policy
            ORDER BY low_m, release_delay_us, policy
            """
        ).fetchall()
        if len(observations) != 320 or unique_keys != 320 or formula_mismatches:
            print(
                "matrix validation failed: "
                f"rows={len(observations)}, unique_keys={unique_keys}, "
                f"response_mismatches={formula_mismatches}",
                file=sys.stderr,
            )
            return 1
        if len(summaries) != 16 or any(row[5] != 20 for row in summaries):
            print("matrix validation failed: expected 16 cells with 20 rows each", file=sys.stderr)
            return 1

        paired_differences = connection.execute(
            f"""
            SELECT repetition,
                   max(CASE WHEN policy = 'fixed_sliced16'
                            THEN hp_response_us END)
                   - max(CASE WHEN policy = 'fifo_unsliced'
                              THEN hp_response_us END) AS delta_us
            FROM {source}
            WHERE low_m = 256 AND low_n = 128 AND low_k = 256
              AND release_delay_us = 20
            GROUP BY repetition
            ORDER BY repetition
            """
        ).fetchall()
        deltas = np.array([float(row[1]) for row in paired_differences])
        if deltas.size != 20:
            print("primary contrast validation failed: expected 20 paired blocks", file=sys.stderr)
            return 1

        generator = np.random.default_rng(20261207)
        bootstrap = np.median(
            deltas[
                generator.choice(
                    deltas.size,
                    size=(20_000, deltas.size),
                    replace=True,
                )
            ],
            axis=1,
        )
        interval = np.quantile(bootstrap, [0.025, 0.975])
        iqr = np.quantile(deltas, 0.75) - np.quantile(deltas, 0.25)
        print(
            f"rows={len(observations)} unique_keys={unique_keys} cells={len(summaries)} "
            f"rows_per_cell=20 response_formula_mismatches={formula_mismatches}"
        )
        print(
            "primary cell: large LP 256x128x256, 20us; "
            "paired delta = fixed_sliced16 - fifo_unsliced (us)"
        )
        print(
            f"paired_delta_median_us={np.median(deltas):.1f} "
            f"paired_delta_iqr_us={iqr:.1f} "
            f"bootstrap_95pct_interval_us=({interval[0]:.1f}, {interval[1]:.1f})"
        )
        print(
            "low_m,release_us,policy,n,hp_median_us,hp_q25_us,hp_q75_us,"
            "hp_min_us,hp_max_us,hp_before_lp,lp_complete_median_us,"
            "stream_span_median_ms"
        )
        for row in summaries:
            print(",".join(str(value) for value in row))
        return 0
    finally:
        connection.close()


if __name__ == "__main__":
    sys.exit(main())
