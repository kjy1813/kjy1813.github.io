from __future__ import annotations

from dataclasses import dataclass
from importlib.util import find_spec
from importlib.metadata import distribution, PackageNotFoundError
from pathlib import Path
import sys
from types import ModuleType
from typing import Literal

from mapping_comparator_cli import ComparatorOptions
from mapping_comparator_process import ComparatorProcessError, FileIdentity, hash_file


PARENT_MODULES = (
    "mapping_comparator.py",
    "mapping_comparator_cli.py",
    "mapping_comparator_contract.py",
    "mapping_comparator_launcher.py",
    "mapping_comparator_supervisor.py",
    "mapping_comparator_modes.py",
    "mapping_comparator_outer_harness.py",
    "mapping_comparator_outer_evidence.py",
    "mapping_comparator_outer_supervisor.py",
    "mapping_comparator_process.py",
    "mapping_comparator_private_evidence.py",
    "mapping_comparator_provenance.py",
    "mapping_comparator_public.py",
    "mapping_comparator_receipt.py",
    "mapping_comparator_receipt_command.py",
    "mapping_comparator_receipt_io.py",
    "mapping_comparator_receipt_model.py",
    "mapping_comparator_stage.py",
    "mapping_holdout_receipt.py",
    "mapping_holdout_cli.py",
    "mapping_frozen_candidate.py",
    "mapping_frozen_config.py",
    "mapping_milp_model.py",
)
SCIPY_MODULES = (
    "mapping_milp.py",
    "mapping_milp_cli.py",
    "mapping_milp_constraints.py",
    "mapping_milp_matrix.py",
    "mapping_milp_provider.py",
    "mapping_milp_solver.py",
    "mapping_milp_timing.py",
)
MANIFEST_SCOPE = (
    "resolved parent interpreter, configured provider, command file operands, "
    "loaded parent modules, explicit project modules, and discoverable NumPy/"
    "SciPy distribution files; native dynamic-loader closure remains unproved"
)


@dataclass(frozen=True, slots=True)
class DependencyProof:
    status: Literal["partial", "unavailable"]
    reason: str
    files: tuple[Path, ...]

    def record(self) -> dict[str, str]:
        return {"status": self.status, "reason": self.reason}


def _command_paths(command: list[str]) -> list[Path]:
    return [Path(token) for token in command if Path(token).is_file()]


def project_modules(options: ComparatorOptions) -> tuple[str, ...]:
    return (*PARENT_MODULES, *(SCIPY_MODULES if options.method == "scipy" else ()))


def _loaded_module_paths() -> tuple[Path, ...]:
    paths: list[Path] = []
    for module in sys.modules.values():
        if not isinstance(module, ModuleType):
            continue
        location = getattr(module, "__file__", None)
        if isinstance(location, str) and Path(location).is_file():
            paths.append(Path(location))
    return tuple(paths)


def _distribution_paths(name: str) -> tuple[tuple[Path, ...], bool]:
    try:
        package = distribution(name)
    except PackageNotFoundError:
        return (), False
    entries = package.files
    if entries is None:
        return (), False
    paths: list[Path] = []
    complete = True
    for entry in entries:
        path = Path(package.locate_file(entry))
        if path.is_file():
            paths.append(path)
        elif not path.exists():
            complete = False
    return tuple(paths), complete


def _package_tree_paths(name: str) -> tuple[Path, ...]:
    specification = find_spec(name)
    if specification is None or specification.submodule_search_locations is None:
        return ()
    paths: list[Path] = []
    for location in specification.submodule_search_locations:
        paths.extend(path for path in Path(location).rglob("*") if path.is_file())
    return tuple(paths)


def dependency_proof(options: ComparatorOptions) -> DependencyProof:
    if options.method != "scipy":
        return DependencyProof(
            "partial", "provider native dynamic-loader closure is not proven", ())
    if options.python_executable.resolve() != Path(sys.executable).resolve():
        return DependencyProof(
            "unavailable", "configured SciPy interpreter environment is external", ())
    files: list[Path] = []
    incomplete: list[str] = []
    for name in ("numpy", "scipy"):
        paths, complete = _distribution_paths(name)
        files.extend(paths)
        files.extend(_package_tree_paths(name))
        if not complete:
            incomplete.append(name)
    if incomplete:
        return DependencyProof(
            "unavailable",
            "distribution metadata is incomplete for " + ", ".join(incomplete),
            tuple(files),
        )
    return DependencyProof(
        "partial",
        "NumPy/SciPy distribution files are hashed but system native loader "
        "dependencies are not proven",
        tuple(files),
    )


def capture_manifest(options: ComparatorOptions,
                     commands: list[list[str]],
                     proof: DependencyProof) -> tuple[FileIdentity, ...]:
    tools = Path(__file__).parent
    flattened = [Path(sys.executable), options.provider]
    for command in commands:
        flattened.extend(_command_paths(command))
    flattened.extend(tools / name for name in project_modules(options))
    flattened.extend(_loaded_module_paths())
    flattened.extend(proof.files)
    identities: list[FileIdentity] = []
    for path in flattened:
        identity = hash_file(path)
        if all(existing.path != identity.path for existing in identities):
            identities.append(identity)
    return tuple(sorted(identities, key=lambda value: str(value.path)))


def manifest_matches(records: list[dict[str, str]]) -> bool:
    for record in records:
        path = Path(record["path"])
        try:
            current = hash_file(path)
        except (ComparatorProcessError, OSError, ValueError):
            return False
        if current.sha256 != record["sha256"]:
            return False
    return True
