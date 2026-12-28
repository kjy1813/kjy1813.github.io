from __future__ import annotations

from pathlib import Path

from mapping_comparator_receipt import (
    ReceiptError,
    read_declared_artifact,
    usable_observation,
)
from mapping_comparator_private_evidence import verify_execution_evidence
from mapping_frozen_candidate import (
    ArtifactError,
    FrozenCandidate,
    load_artifact_bytes,
)


def load_replay_artifact(
        path: Path, private_execution_evidence: Path | None = None
        ) -> FrozenCandidate:
    try:
        comparator_receipt, content = read_declared_artifact(path)
    except ReceiptError as error:
        raise ArtifactError(
            detail=f"comparator receipt rejected: {error.reason}") from error
    evidence_verified = False
    if comparator_receipt is None:
        if private_execution_evidence is not None:
            raise ArtifactError(
                detail="private execution evidence is unexpected")
    elif comparator_receipt.schema_version == 4:
        if private_execution_evidence is None:
            raise ArtifactError(
                detail="private execution evidence is required")
        try:
            verify_execution_evidence(
                private_execution_evidence, comparator_receipt)
        except ReceiptError as error:
            raise ArtifactError(
                detail=f"private execution evidence rejected: {error.reason}") \
                from error
        evidence_verified = True
    elif private_execution_evidence is not None:
        raise ArtifactError(
            detail="private execution evidence is unexpected")
    if comparator_receipt is not None and not usable_observation(
            comparator_receipt,
            private_execution_evidence_verified=evidence_verified):
        raise ArtifactError(
            detail="comparator receipt classification is not usable")
    return load_artifact_bytes(content)
