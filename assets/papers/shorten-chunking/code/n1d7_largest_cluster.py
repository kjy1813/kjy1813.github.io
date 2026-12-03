"""Deterministic largest-cluster medoid selection for N1.7 endpoints."""

from __future__ import annotations

import math
from array import array
from dataclasses import dataclass
from typing import TYPE_CHECKING, Final, override

import numpy as np

if TYPE_CHECKING:
    from numpy.typing import NDArray

    from aisa_vla.gr00t.n1d7_types import N1d7ClusterRepresentative

    type EndpointVectors = NDArray[np.floating]

_VECTOR_RANK: Final = 2
_SHAPE_ERROR: Final = "expected nonempty aligned [S,F] vectors and [S] IDs"
_FINITE_ERROR: Final = "vectors and nonnegative threshold must be finite"
_ID_ERROR: Final = "candidate IDs must be a permutation of 0..S-1"
CLUSTER_TIE_BREAK: Final = "largest-size_then-lowest-member-id"
MEDOID_TIE_BREAK: Final = "minimum-distance_then-lowest-candidate-id"
CENTROID_NEAREST_TIE_BREAK: Final = "minimum-centroid-distance_then-lowest-candidate-id"


@dataclass(frozen=True, slots=True)
class N1d7LargestClusterSelection:
    """Canonical members and actual medoid/centroid-nearest candidate IDs."""

    member_ids: tuple[int, ...]
    medoid_id: int
    centroid_nearest_id: int

    def representative_id(self, representative: N1d7ClusterRepresentative) -> int:
        """Return the actual cluster member chosen by one named representative rule."""
        return {
            "medoid": self.medoid_id,
            "centroid-nearest": self.centroid_nearest_id,
        }[representative]


@dataclass(frozen=True, slots=True)
class N1d7LargestClusterInputError(ValueError):
    """Report malformed endpoint geometry or candidate identity."""

    detail: str

    @override
    def __str__(self) -> str:
        return self.detail


def select_largest_cluster(
    vectors: EndpointVectors,
    candidate_ids: NDArray[np.int64],
    threshold: float,
) -> N1d7LargestClusterSelection:
    """Select a threshold component and its minimum-distance actual member."""
    values: NDArray[np.float64] = np.asarray(vectors, dtype=np.float64)
    ids: NDArray[np.int64] = np.asarray(candidate_ids, dtype=np.int64)
    candidate_count = len(values)
    if values.ndim != _VECTOR_RANK or candidate_count == 0 or ids.shape != (candidate_count,):
        raise N1d7LargestClusterInputError(_SHAPE_ERROR)
    coordinate_values = array("d")
    coordinate_values.frombytes(values.tobytes(order="C"))
    dimension_count = len(coordinate_values) // candidate_count
    if dimension_count == 0:
        raise N1d7LargestClusterInputError(_SHAPE_ERROR)
    if not bool(np.isfinite(values).all()) or not math.isfinite(threshold) or threshold < 0.0:
        raise N1d7LargestClusterInputError(_FINITE_ERROR)
    if not np.array_equal(np.sort(ids), np.arange(candidate_count, dtype=np.int64)):
        raise N1d7LargestClusterInputError(_ID_ERROR)

    distances: NDArray[np.float64] = np.linalg.norm(values[:, None, :] - values[None, :, :], axis=2)
    distance_values = array("d")
    distance_values.frombytes(np.ascontiguousarray(distances).tobytes(order="C"))
    canonical_ids = _integer_values(ids)
    adjacency = array("B", (distance <= threshold for distance in distance_values))
    components = _connected_components(adjacency, candidate_count)
    selected = min(
        components,
        key=lambda indices: (-len(indices), min(canonical_ids[index] for index in indices)),
    )
    medoid_index = min(
        selected,
        key=lambda index: (
            sum(distance_values[index * candidate_count + other] for other in selected),
            canonical_ids[index],
        ),
    )
    centroid = tuple(
        math.fsum(
            coordinate_values[index * dimension_count + dimension] for index in selected
        )
        / len(selected)
        for dimension in range(dimension_count)
    )
    centroid_nearest_index = min(
        selected,
        key=lambda index: (
            math.sqrt(
                math.fsum(
                    (coordinate_values[index * dimension_count + dimension] - centroid[dimension])
                    ** 2
                    for dimension in range(dimension_count)
                )
            ),
            canonical_ids[index],
        ),
    )
    return N1d7LargestClusterSelection(
        tuple(sorted(canonical_ids[index] for index in selected)),
        canonical_ids[medoid_index],
        canonical_ids[centroid_nearest_index],
    )


def _connected_components(
    adjacency: array[int], candidate_count: int
) -> tuple[tuple[int, ...], ...]:
    labels = [-1] * candidate_count
    components: list[tuple[int, ...]] = []
    for root in range(candidate_count):
        if labels[root] >= 0:
            continue
        labels[root] = len(components)
        pending = [root]
        members: list[int] = []
        while pending:
            current = pending.pop()
            members.append(current)
            neighbors = tuple(
                index
                for index in range(candidate_count)
                if adjacency[current * candidate_count + index] and labels[index] < 0
            )
            for index in neighbors:
                labels[index] = labels[root]
            pending.extend(neighbors)
        components.append(tuple(sorted(members)))
    return tuple(components)


def _integer_values(values: NDArray[np.int64]) -> tuple[int, ...]:
    result: array[int] = array("q")
    result.frombytes(np.ascontiguousarray(values).tobytes(order="C"))
    return tuple(result)


__all__ = (
    "CENTROID_NEAREST_TIE_BREAK",
    "CLUSTER_TIE_BREAK",
    "MEDOID_TIE_BREAK",
    "N1d7LargestClusterInputError",
    "N1d7LargestClusterSelection",
    "select_largest_cluster",
)
