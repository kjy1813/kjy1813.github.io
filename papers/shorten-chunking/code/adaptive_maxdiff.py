"""Threshold-free action-horizon selection using AAC total entropy."""

from __future__ import annotations

from dataclasses import dataclass, replace
from time import perf_counter_ns
from typing import TYPE_CHECKING, Final, override

import numpy as np

from aisa_vla.adaptive_chunking import AdaptiveChunkingConfig, AdaptiveExecutionSelector

if TYPE_CHECKING:
    from aisa_vla.adaptive_chunking import AdaptiveSelection
    from aisa_vla.contracts import PredictionResult

ADAPTIVE_MAXDIFF_HORIZON: Final = 40
ADAPTIVE_MAXDIFF_MAX_CHUNK: Final = 16
ADAPTIVE_MAXDIFF_MIN_CHUNK: Final = 8
ADAPTIVE_MAXDIFF_MIN_SUPPORTED_CHUNK: Final = 2
ADAPTIVE_MAXDIFF_SAFETY_MARGIN: Final = 2
ADAPTIVE_MAXDIFF_MAX_SAFETY_MARGIN: Final = 3
_TOTAL_ENTROPY_FIELD: Final = "total_entropy"
_MIN_CHUNK_FIELD: Final = "min_chunk"
_SAFETY_MARGIN_FIELD: Final = "safety_margin"


@dataclass(frozen=True, slots=True)
class AdaptiveMaxDiffError(ValueError):
    """Describe invalid AAC entropy input for adaptive-maxdiff."""

    field: str
    detail: str

    @override
    def __str__(self) -> str:
        return f"invalid adaptive-maxdiff {self.field}: {self.detail}"


@dataclass(frozen=True, slots=True)
class AdaptiveMaxDiffDecision:
    """Record the full entropy curve and the resulting bounded horizon."""

    total_entropy: tuple[float, ...]
    prefix_mean: tuple[float, ...]
    delta: tuple[float, ...]
    h_peak: int | None
    k_rise: int | None
    selected_h: int


@dataclass(frozen=True, slots=True)
class AdaptiveMaxDiffConfig:
    """Configure the adaptive-maxdiff execution bounds and safety offset."""

    min_chunk: int = ADAPTIVE_MAXDIFF_MIN_CHUNK
    safety_margin: int = ADAPTIVE_MAXDIFF_SAFETY_MARGIN

    def __post_init__(self) -> None:
        """Reject minimum horizons outside adaptive execution's supported range."""
        if (
            type(self.min_chunk) is not int
            or not ADAPTIVE_MAXDIFF_MIN_SUPPORTED_CHUNK
            <= self.min_chunk
            <= ADAPTIVE_MAXDIFF_MAX_CHUNK
        ):
            raise AdaptiveMaxDiffError(_MIN_CHUNK_FIELD, "must be an integer in [2,16]")
        if (
            type(self.safety_margin) is not int
            or not 1 <= self.safety_margin <= ADAPTIVE_MAXDIFF_MAX_SAFETY_MARGIN
        ):
            raise AdaptiveMaxDiffError(_SAFETY_MARGIN_FIELD, "must be an integer in [1,3]")


DEFAULT_ADAPTIVE_MAXDIFF_CONFIG: Final = AdaptiveMaxDiffConfig()


def adaptive_maxdiff_decision(
    total_entropy: tuple[float, ...],
    *,
    min_chunk: int = ADAPTIVE_MAXDIFF_MIN_CHUNK,
    safety_margin: int = ADAPTIVE_MAXDIFF_SAFETY_MARGIN,
) -> AdaptiveMaxDiffDecision:
    """Select from the first maximum adjacent delta of all H=40 AAC entropies."""
    config = AdaptiveMaxDiffConfig(min_chunk, safety_margin)
    if len(total_entropy) != ADAPTIVE_MAXDIFF_HORIZON:
        raise AdaptiveMaxDiffError(_TOTAL_ENTROPY_FIELD, "must contain exactly 40 values")
    values = np.asarray(total_entropy, dtype=np.float64)
    if not np.all(np.isfinite(values)):
        raise AdaptiveMaxDiffError(_TOTAL_ENTROPY_FIELD, "all values must be finite")
    prefix_mean = np.cumsum(values, dtype=np.float64) / np.arange(
        1,
        ADAPTIVE_MAXDIFF_HORIZON + 1,
        dtype=np.float64,
    )
    delta = np.diff(prefix_mean)
    if float(np.max(delta)) <= 0.0:
        h_peak = None
        k_rise = None
        selected_h = ADAPTIVE_MAXDIFF_MAX_CHUNK
    else:
        h_peak = int(np.argmax(delta)) + 1
        k_rise = h_peak + 1
        selected_h = max(
            config.min_chunk,
            min(ADAPTIVE_MAXDIFF_MAX_CHUNK, k_rise - config.safety_margin),
        )
    return AdaptiveMaxDiffDecision(
        tuple(map(float, values)),
        tuple(map(float, prefix_mean)),
        tuple(map(float, delta)),
        h_peak,
        k_rise,
        selected_h,
    )


@dataclass(frozen=True, slots=True)
class AdaptiveMaxDiffDiagnostic:
    """Pair generated horizon metadata with the replayable max-delta decision."""

    generated_h: int
    min_chunk: int
    decision: AdaptiveMaxDiffDecision
    safety_margin: int = ADAPTIVE_MAXDIFF_SAFETY_MARGIN


class AdaptiveMaxDiffExecutionSelector:
    """Reuse AAC entropy estimation and select an H=40 execution prefix."""

    _base: AdaptiveExecutionSelector
    _config: AdaptiveMaxDiffConfig
    _last_duration_ns: int | None
    _last_diagnostic: AdaptiveMaxDiffDiagnostic | None

    def __init__(
        self,
        adaptive_config: AdaptiveChunkingConfig,
        maxdiff_config: AdaptiveMaxDiffConfig = DEFAULT_ADAPTIVE_MAXDIFF_CONFIG,
    ) -> None:
        """Bind the unchanged AAC estimator and initialize one-shot diagnostics."""
        self._base = AdaptiveExecutionSelector(adaptive_config)
        self._config = maxdiff_config
        self._last_duration_ns = None
        self._last_diagnostic = None

    def reset_episode(self) -> None:
        """Clear selector timing and diagnostics between episodes."""
        self._last_duration_ns = None
        self._last_diagnostic = None

    def take_adaptive_maxdiff_duration_ns(self) -> int | None:
        """Consume timing for the most recent horizon decision."""
        duration = self._last_duration_ns
        self._last_duration_ns = None
        return duration

    def take_adaptive_maxdiff_diagnostic(self) -> AdaptiveMaxDiffDiagnostic | None:
        """Consume the most recent replayable entropy-curve decision."""
        diagnostic = self._last_diagnostic
        self._last_diagnostic = None
        return diagnostic

    def __call__(
        self,
        prediction: PredictionResult,
        prediction_horizon: int,
        action_group: str,
    ) -> AdaptiveSelection:
        """Compute AAC uncertainty and return its threshold-free max-delta prefix."""
        selection = self._base(prediction, prediction_horizon, action_group)
        started_ns = perf_counter_ns()
        decision = adaptive_maxdiff_decision(
            tuple(map(float, selection.total)),
            min_chunk=self._config.min_chunk,
            safety_margin=self._config.safety_margin,
        )
        self._last_duration_ns = perf_counter_ns() - started_ns
        self._last_diagnostic = AdaptiveMaxDiffDiagnostic(
            prediction_horizon,
            self._config.min_chunk,
            decision,
            self._config.safety_margin,
        )
        return replace(selection, selected_h=decision.selected_h)


__all__ = (
    "ADAPTIVE_MAXDIFF_HORIZON",
    "ADAPTIVE_MAXDIFF_MAX_CHUNK",
    "ADAPTIVE_MAXDIFF_MAX_SAFETY_MARGIN",
    "ADAPTIVE_MAXDIFF_MIN_CHUNK",
    "ADAPTIVE_MAXDIFF_MIN_SUPPORTED_CHUNK",
    "ADAPTIVE_MAXDIFF_SAFETY_MARGIN",
    "DEFAULT_ADAPTIVE_MAXDIFF_CONFIG",
    "AdaptiveMaxDiffConfig",
    "AdaptiveMaxDiffDecision",
    "AdaptiveMaxDiffDiagnostic",
    "AdaptiveMaxDiffError",
    "AdaptiveMaxDiffExecutionSelector",
    "adaptive_maxdiff_decision",
)
