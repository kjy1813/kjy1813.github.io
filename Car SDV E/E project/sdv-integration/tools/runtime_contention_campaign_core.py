from __future__ import annotations

from dataclasses import dataclass
from typing import Final

CAMPAIGN_ORDERS: Final = (
    ("cpu-only", "host-control", "gpu-compute", "gpu-memory"),
    ("host-control", "gpu-compute", "gpu-memory", "cpu-only"),
    ("gpu-compute", "gpu-memory", "cpu-only", "host-control"),
    ("gpu-memory", "cpu-only", "host-control", "gpu-compute"),
    ("gpu-memory", "gpu-compute", "host-control", "cpu-only"),
    ("gpu-compute", "host-control", "cpu-only", "gpu-memory"),
    ("host-control", "cpu-only", "gpu-memory", "gpu-compute"),
    ("cpu-only", "gpu-memory", "gpu-compute", "host-control"),
)
GPU_PERIOD_US: Final = 4_000
GPU_PERIOD_NS: Final = GPU_PERIOD_US * 1_000


@dataclass(frozen=True, slots=True)
class CampaignRun:
    block: int
    position: int
    condition: str

    @property
    def directory_name(self) -> str:
        return f"b{self.block:02d}-p{self.position:02d}-{self.condition}"

    @property
    def cpu_label(self) -> str:
        return f"contention-{self.condition}-b{self.block:02d}"

    @property
    def expected_cpu_run_id(self) -> str:
        return f"{self.cpu_label}-r1"


def campaign_runs() -> tuple[CampaignRun, ...]:
    return tuple(
        CampaignRun(block, position, condition)
        for block, order in enumerate(CAMPAIGN_ORDERS, start=1)
        for position, condition in enumerate(order, start=1)
    )
