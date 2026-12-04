"""Opt-in survivor decisions for the N1.7 dynamic denoising schedule."""

from __future__ import annotations

from array import array
from dataclasses import dataclass
from typing import TYPE_CHECKING, Final

import numpy as np

from aisa_vla.gr00t.n1d7_largest_cluster import (
    N1d7LargestClusterInputError,
    select_largest_cluster,
)

if TYPE_CHECKING:
    from numpy.typing import NDArray

    from aisa_vla.gr00t.n1d7_largest_cluster import N1d7LargestClusterSelection
    from aisa_vla.gr00t.n1d7_types import (
        N1d7ClusterRepresentative,
        N1d7DynamicSchedule,
        N1d7DynamicSelector,
        N1d7SelectorProfileName,
    )
    from aisa_vla.gr00t.tensor_ops import FloatArray, Tensor, TensorOps

_SECOND_STEP: Final = 2
_THIRD_STEP: Final = 3
_ENDPOINT_RANK: Final = 3
_ACTION_GEOMETRY_RANK: Final = 3
_ACTION_GEOMETRY_EMPTY: Final = "decoded action geometry must contain candidate coordinates"
DEFAULT_STAGE_SCALES: Final = (2.7948977, 2.53931777, 2.22977709, 1.87448268)


@dataclass(frozen=True, slots=True)
class N1d7SelectorProfile:
    """Frozen geometry and runtime dimensions for one calibrated selector rule."""

    name: N1d7SelectorProfileName
    prefix: int
    valid_indices: tuple[int, ...]
    stage_scales: tuple[float, float, float, float]
    epsilon: float
    normalized_threshold: float
    expected_horizon: int
    expected_sample_count: int
    expected_denoising_steps: int
    expected_action_dim: int

    def require_runtime(
        self,
        actual: tuple[int, int, int, int],
    ) -> None:
        """Reject runtime dimensions that differ from the calibrated campaign."""
        expected = (
            self.expected_horizon,
            self.expected_sample_count,
            self.expected_denoising_steps,
            self.expected_action_dim,
        )
        if actual != expected:
            detail = f"selector profile {self.name} requires H/S/K/D={expected}, received {actual}"
            raise N1d7LargestClusterInputError(detail)


H16_PREFIX_H2_SELECTOR_PROFILE: Final = N1d7SelectorProfile(
    name="h16-prefix-h2-step-medianNN",
    prefix=2,
    valid_indices=(0, 1, 2, 3, 4, 5, 6),
    stage_scales=(0.127381483, 0.101865556, 0.0804573643, 0.0515965349),
    epsilon=1e-12,
    normalized_threshold=1.0,
    expected_horizon=16,
    expected_sample_count=8,
    expected_denoising_steps=4,
    expected_action_dim=132,
)


@dataclass(frozen=True, slots=True)
class N1d7SurvivorSelection:
    """Physical survivor rows paired with optional canonical cluster decisions."""

    indices: np.ndarray
    clusters: tuple[N1d7LargestClusterSelection, ...] | None


def selector_profile(name: N1d7SelectorProfileName | None) -> N1d7SelectorProfile | None:
    """Resolve an explicitly named immutable selector profile."""
    match name:
        case None:
            return None
        case "h16-prefix-h2-step-medianNN":
            return H16_PREFIX_H2_SELECTOR_PROFILE


@dataclass(frozen=True, slots=True)
class N1d7DynamicSelection:
    """Resolve scheduled survivor rows from fixed IDs or endpoint geometry."""

    selector: N1d7DynamicSelector
    batch_size: int
    sample_count: int
    threshold: float | None
    profile: N1d7SelectorProfile | None = None
    candidate_ids: tuple[int, ...] | None = None
    representative: N1d7ClusterRepresentative = "medoid"

    def survivor_indices(
        self,
        endpoint: Tensor | None,
        next_count: int,
        tensor_ops: TensorOps,
        normalization_scale: float = 1.0,
    ) -> np.ndarray:
        """Return flat physical rows in batch order for one compaction boundary."""
        return self.select(endpoint, next_count, tensor_ops, normalization_scale).indices

    def select(
        self,
        endpoint: Tensor | None,
        next_count: int,
        tensor_ops: TensorOps,
        normalization_scale: float = 1.0,
    ) -> N1d7SurvivorSelection:
        """Return physical survivor rows and the canonical cluster decisions."""
        match self.selector:
            case "fixed":
                return N1d7SurvivorSelection(np.arange(next_count, dtype=np.int64), None)
            case "largest-cluster":
                if endpoint is None:
                    detail = "selection requires predicted endpoint geometry"
                    raise N1d7LargestClusterInputError(detail)
        return self._largest_cluster_selection(
            endpoint,
            tensor_ops,
            normalization_scale,
        )

    def select_action_geometry(
        self,
        vectors: FloatArray,
        next_count: int,
        normalization_scale: float,
    ) -> N1d7SurvivorSelection:
        """Select a centroid-nearest member from decoded [B,S,F] action vectors."""
        match self.selector:  # noqa: MATCH_OK - pyright proves the selector literal union exhaustive
            case "fixed":
                if next_count > self.sample_count:
                    detail = "fixed survivor count cannot exceed sample_count"
                    raise N1d7LargestClusterInputError(detail)
                return N1d7SurvivorSelection(np.arange(next_count, dtype=np.int64), None)
            case "largest-cluster":
                if self.threshold is None:
                    detail = "decoded action geometry requires a cluster threshold"
                    raise N1d7LargestClusterInputError(detail)
                vector_values = array("f")
                vector_values.frombytes(vectors.tobytes(order="C"))
                batch_candidates = self.batch_size * self.sample_count
                feature_count = len(vector_values) // batch_candidates
                if (
                    vectors.ndim != _ACTION_GEOMETRY_RANK
                    or vectors.shape[:2] != (self.batch_size, self.sample_count)
                    or feature_count < 1
                    or next_count != self.batch_size
                ):
                    detail = (
                        "decoded action geometry must have shape [B,S,F] and one survivor "
                        f"per batch; received {vectors.shape}"
                    )
                    raise N1d7LargestClusterInputError(detail)
                if not np.isfinite(normalization_scale) or normalization_scale <= 0.0:
                    detail = "normalization scale must be finite and positive"
                    raise N1d7LargestClusterInputError(detail)
                ids = (
                    np.arange(self.sample_count, dtype=np.int64)
                    if self.candidate_ids is None
                    else np.asarray(self.candidate_ids, dtype=np.int64)
                )
                selections: list[N1d7LargestClusterSelection] = []
                for batch in range(self.batch_size):
                    candidate_vectors: list[list[float]] = [
                        [
                            vector_values[
                                (batch * self.sample_count + candidate) * feature_count + feature
                            ]
                            / normalization_scale
                            for feature in range(feature_count)
                        ]
                        for candidate in range(self.sample_count)
                    ]
                    scaled: NDArray[np.float64] = np.array(
                        candidate_vectors,
                        dtype=np.float64,
                    )
                    selections.append(select_largest_cluster(scaled, ids, self.threshold))
                return self._survivor_selection(tuple(selections))

    def _largest_cluster_selection(
        self,
        endpoint: Tensor,
        tensor_ops: TensorOps,
        normalization_scale: float,
    ) -> N1d7SurvivorSelection:
        selections = self.largest_cluster_selections(
            endpoint,
            tensor_ops,
            normalization_scale,
        )
        return self._survivor_selection(selections)

    def _survivor_selection(
        self,
        selections: tuple[N1d7LargestClusterSelection, ...],
    ) -> N1d7SurvivorSelection:
        ids = (
            np.arange(self.sample_count, dtype=np.int64)
            if self.candidate_ids is None
            else np.asarray(self.candidate_ids, dtype=np.int64)
        )
        candidate_values = _integer_values(ids)
        survivors = np.empty(self.batch_size, dtype=np.int64)
        for batch, selection in enumerate(selections):
            selected_id = selection.representative_id(self.representative)
            physical_row = candidate_values.index(selected_id)
            survivors[batch] = batch * self.sample_count + physical_row
        return N1d7SurvivorSelection(survivors, selections)

    def largest_cluster_selections(
        self,
        endpoint: Tensor,
        tensor_ops: TensorOps,
        normalization_scale: float,
    ) -> tuple[N1d7LargestClusterSelection, ...]:
        """Return canonical cluster decisions for every batch item."""
        threshold = (
            self.profile.normalized_threshold if self.profile is not None else self.threshold
        )
        if threshold is None:
            detail = "largest-cluster selection requires a threshold"
            raise N1d7LargestClusterInputError(detail)
        ids = (
            np.arange(self.sample_count, dtype=np.int64)
            if self.candidate_ids is None
            else np.asarray(self.candidate_ids, dtype=np.int64)
        )
        values: NDArray[np.float32] = tensor_ops.to_numpy(endpoint)
        if self.profile is None:
            expected_rows = self.batch_size * self.sample_count
            if values.size == 0 or values.size % expected_rows != 0:
                detail = "endpoint must contain aligned nonempty B*S vectors"
                raise N1d7LargestClusterInputError(detail)
            vectors: NDArray[np.float32] = np.asarray(
                values.reshape(self.batch_size, self.sample_count, -1),
                dtype=np.float32,
            )
            scaled: NDArray[np.float32] = np.asarray(
                vectors / normalization_scale,
                dtype=np.float32,
            )
            return _select_batches(scaled, ids, threshold, self.batch_size)
        expected_shape = (
            self.batch_size * self.sample_count,
            self.profile.expected_horizon,
            self.profile.expected_action_dim,
        )
        if values.ndim != _ENDPOINT_RANK or values.shape != expected_shape:
            detail = (
                f"selector profile {self.profile.name} requires endpoint [B*S,H,D]="
                f"{expected_shape}, received {values.shape}"
            )
            raise N1d7LargestClusterInputError(detail)
        selected: NDArray[np.float64] = np.asarray(values, dtype=np.float64)[
            :, : self.profile.prefix, self.profile.valid_indices
        ]
        vectors64: NDArray[np.float64] = selected.reshape(
            self.batch_size,
            self.sample_count,
            -1,
        )
        scaled64: NDArray[np.float64] = np.asarray(
            vectors64 / (normalization_scale + self.profile.epsilon),
            dtype=np.float64,
        )
        return _select_batches(scaled64, ids, threshold, self.batch_size)


def _select_batches(
    vectors: NDArray[np.floating],
    ids: NDArray[np.int64],
    threshold: float,
    batch_size: int,
) -> tuple[N1d7LargestClusterSelection, ...]:
    selections: list[N1d7LargestClusterSelection] = []
    sample_count = len(ids)
    for batch in range(batch_size):
        batch_vectors: NDArray[np.float64] = np.asarray(
            vectors[batch : batch + 1].reshape(sample_count, -1),
            dtype=np.float64,
        )
        selections.append(select_largest_cluster(batch_vectors, ids, threshold))
    return tuple(selections)


def _integer_values(values: NDArray[np.int64]) -> tuple[int, ...]:
    result: array[int] = array("q")
    result.frombytes(np.ascontiguousarray(values).tobytes(order="C"))
    return tuple(result)


def scheduled_count(
    schedule: N1d7DynamicSchedule,
    survivor_count: int,
    next_step: int,
    full_count: int,
) -> int:
    """Return the active flat width after the completed denoising step."""
    if schedule == "full":
        return full_count
    if schedule == "step1" and next_step >= 1:
        return survivor_count
    if schedule == "step2" and next_step >= _SECOND_STEP:
        return survivor_count
    if schedule == "step3" and next_step >= _THIRD_STEP:
        return survivor_count
    return full_count


__all__ = (
    "DEFAULT_STAGE_SCALES",
    "H16_PREFIX_H2_SELECTOR_PROFILE",
    "N1d7DynamicSelection",
    "N1d7SelectorProfile",
    "N1d7SurvivorSelection",
    "scheduled_count",
    "selector_profile",
)
