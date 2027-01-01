from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True, slots=True)
class ReplayOptions:
    provider: Path
    artifact: Path
    holdout_seed: int
    private_execution_evidence: Path | None


@dataclass(frozen=True, slots=True)
class ReplayInputError(Exception):
    detail: str

    def __str__(self) -> str:
        return self.detail


def usage() -> str:
    return (
        "mapping_holdout.py --provider PATH --artifact PATH "
        "--holdout-seed UINT64 [--private-execution-evidence PATH]"
    )


def parse(argv: list[str]) -> ReplayOptions:
    allowed = {
        "--provider", "--artifact", "--holdout-seed",
        "--private-execution-evidence",
    }
    values: dict[str, str] = {}
    index = 0
    while index < len(argv):
        option = argv[index]
        if option == "--help":
            print(usage())
            raise SystemExit(0)
        if option not in allowed:
            raise ReplayInputError(detail=f"unknown option: {option}")
        if option in values:
            raise ReplayInputError(detail=f"duplicate {option}")
        if index + 1 >= len(argv):
            raise ReplayInputError(detail=f"{option} requires a value")
        values[option] = argv[index + 1]
        index += 2
    required = {"--provider", "--artifact", "--holdout-seed"}
    if not required.issubset(values):
        raise ReplayInputError(
            detail="provider, artifact, and holdout seed are required")
    try:
        holdout_seed = int(values["--holdout-seed"])
    except ValueError as error:
        raise ReplayInputError(detail="holdout seed must be an integer") from error
    if not 0 <= holdout_seed <= 2**64 - 1:
        raise ReplayInputError(detail="holdout seed is outside uint64 range")
    evidence = values.get("--private-execution-evidence")
    return ReplayOptions(
        provider=Path(values["--provider"]),
        artifact=Path(values["--artifact"]),
        holdout_seed=holdout_seed,
        private_execution_evidence=Path(evidence) if evidence is not None else None,
    )
