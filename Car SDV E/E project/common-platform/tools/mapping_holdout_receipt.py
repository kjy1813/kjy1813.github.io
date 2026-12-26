from __future__ import annotations

from pathlib import Path

from mapping_comparator_receipt import (
    ReceiptError,
    read_declared_artifact,
    usable_observation,
)
from mapping_frozen_candidate import (
    ArtifactError,
    FrozenCandidate,
    load_artifact_bytes,
)


def load_replay_artifact(path: Path) -> FrozenCandidate:
    try:
        comparator_receipt, content = read_declared_artifact(path)
    except ReceiptError as error:
        raise ArtifactError(
            detail=f"comparator receipt rejected: {error.reason}") from error
    if comparator_receipt is not None and not usable_observation(
            comparator_receipt):
        raise ArtifactError(
            detail="comparator receipt classification is not usable")
    return load_artifact_bytes(content)
