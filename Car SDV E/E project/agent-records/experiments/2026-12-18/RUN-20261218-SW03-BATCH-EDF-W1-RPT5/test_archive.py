#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.12"
# dependencies = ["numpy==2.5.5"]
# ///

# --- How to run ---
# From this bundle: uv run --offline test_archive.py

from __future__ import annotations

import hashlib
import json
from pathlib import Path
from typing import Final

EXPECTED_RAW_HASHES: Final[dict[str, str]] = {
    "SW03-BATCH-per-job-R1-20261218.csv": "323ca229c0e6792e60a37073b60962e5b9ceb0e9dcdf5ea899426017ab5ef575",
    "SW03-BATCH-per-job-R2-20261218.csv": "7745f97ced8ba0a475ff9586c52c324e6ff1c4db7299a57b04a0cadc405fe3da",
    "SW03-BATCH-per-job-R3-20261218.csv": "e88827628bbbde66c3d21610f1aecad98e4eb0155d836caae4751a2a92703aa3",
    "SW03-BATCH-per-job-R4-20261218.csv": "bd6deddb4198af46ff0c6b35a8b5e880312d9442315d0fa06a21603e1456bebf",
    "SW03-BATCH-per-job-R5-20261218.csv": "b98f4e7c96d699649bb8274db8611e008c493a989934d0cf6287df9eb049b8bc",
    "SW03-BATCH-same-release-batch-R1-20261218.csv": "d8e6b4a9a231642f5484972b728d92bc02fbf0f5e029338eb1933230557e5987",
    "SW03-BATCH-same-release-batch-R2-20261218.csv": "a4c3d74c7f93bc13f8e83abbbeeebeebebd07fdc8a19ff746cfc310509a93802",
    "SW03-BATCH-same-release-batch-R3-20261218.csv": "0a4d1ece780d3c432a9c95c022548d4015a365df14203e2517209e244b051d74",
    "SW03-BATCH-same-release-batch-R4-20261218.csv": "dcb4c9e507d387ae74455d47f10412f11d580332feaa5f44c79e6918089bd1f8",
    "SW03-BATCH-same-release-batch-R5-20261218.csv": "ed2648a3170ba8304230bf413b448fb7bec50bf4ee36564746b2e8e29875cfc0",
}


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> None:
    bundle = Path(__file__).resolve().parent
    raw = bundle / "raw"
    actual = {path.name: digest(path) for path in raw.glob("*.csv")}
    assert actual == EXPECTED_RAW_HASHES

    analysis = json.loads((bundle / "analysis.json").read_text(encoding="utf-8"))
    by_run = {(row["admission_mode"], row["repetition"]): row for row in analysis["by_run"]}
    assert [by_run[("per-job", repetition)]["deadline_miss_count"] for repetition in range(1, 6)] == [5, 14, 10, 12, 2]
    assert [by_run[("same-release-batch", repetition)]["deadline_miss_count"] for repetition in range(1, 6)] == [0, 0, 0, 0, 0]
    assert [by_run[("per-job", repetition)]["b_start_before_c_enqueue_count"] for repetition in range(1, 6)] == [5, 14, 12, 13, 2]
    assert [by_run[("per-job", repetition)]["complete_release_group_count"] for repetition in range(1, 6)] == [0, 10, 10, 0, 0]
    assert [by_run[("same-release-batch", repetition)]["complete_release_group_count"] for repetition in range(1, 6)] == [30, 30, 30, 30, 30]
    assert all(row["terminal_conservation"] for row in analysis["by_run"])
    assert analysis["integrity"] == {
        "rows": 900,
        "source_runs": 10,
        "trace_event_count": 3600,
        "trace_loss_count": 0,
        "missing_trace_rows": 0,
        "telemetry_incomplete_rows": 0,
    }


if __name__ == "__main__":
    main()
