from __future__ import annotations

import hashlib
import json
import os
import stat
import subprocess
import sys
from pathlib import Path

import pytest

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))

import operator_study  # noqa: E402
import operator_study_support  # noqa: E402
from operator_study import cooperative_lock, execute  # noqa: E402
from operator_study_support import observe_host, validate_metrics  # noqa: E402


def make_fixture(root: Path, *, fail: bool = False, missing_metrics: bool = False, mutate_binary: bool = False) -> tuple[Path, Path, Path]:
    fake = root / "fake.py"
    metrics_condition = "pathlib.Path(bundle).name != 'run-a'" if missing_metrics else "'no-metrics' not in sys.argv"
    mutation_condition = "pathlib.Path(bundle).name == 'run-a'" if mutate_binary else "'mutate' in sys.argv"
    failure_condition = "'fixed-guard' in sys.argv" if fail else "'fail' in sys.argv"
    fake.write_text(f"#!/usr/bin/env python3\nimport hashlib, json, pathlib, sys\nargs=sys.argv\nbundle=pathlib.Path(args[args.index('--bundle-output')+1])\nbundle.mkdir(mode=0o700)\nif {metrics_condition}:\n normalized_config = {{'run_id': args[1], 'repetitions': 1, 'jobs': 10, 'work_iterations': 100, 'workers': 1, 'queue_capacity': 10, 'policy': args[7], 'tracing_enabled': True, 'period_ns': 1000000, 'relative_deadline_ns': 1000000, 'seed': 23, 'result_freshness_limit_ns': 5000000, 'source_sample_period_ns': 1000000, 'observed_cpu_list': '0'}}\n for name in ('decisions.csv', 'source_samples.csv'):\n  (bundle/name).write_text('{{}}\\n', encoding='utf-8')\n (bundle/'config.json').write_text(json.dumps(normalized_config) + '\\n', encoding='utf-8')\n (bundle/'result.csv').write_text('run_id,task_id,sequence,terminal_status,actual_response_ns\\n' + '\\n'.join((f'{{args[1]}}-r1,task-{{index}},0,{{status}},{{response}}' for index, (status, response) in enumerate(((\"COMPLETED_ON_TIME\", 1000000), (\"LATE\", 2000000), (\"DROPPED\", \"\"), (\"COMPLETED_ON_TIME\", 1000000), (\"LATE\", 2000000), (\"DROPPED\", \"\"), (\"COMPLETED_ON_TIME\", 1000000), (\"LATE\", 2000000), (\"DROPPED\", \"\"), (\"COMPLETED_ON_TIME\", 1000000)))) + '\\n', encoding='utf-8')\n print('offered_count=10', file=sys.stderr)\n print('deadline_miss_count=1', file=sys.stderr)\n print('dropped_count=3', file=sys.stderr)\n print('completed_on_time_count=4', file=sys.stderr)\n print('late_count=3', file=sys.stderr)\n print('expired_before_work_count=0', file=sys.stderr)\n print('expired_after_work_count=0', file=sys.stderr)\n print('unfinished_after_drain_count=0', file=sys.stderr)\n print('result_freshness_valid_count=8', file=sys.stderr)\n print('result_freshness_stale_count=1', file=sys.stderr)\n print('result_freshness_unknown_count=1', file=sys.stderr)\n print('result_freshness_evaluated_count=10', file=sys.stderr)\n print('result_freshness_known_count=9', file=sys.stderr)\n print('terminal_conservation_count=10', file=sys.stderr)\n artifacts = [{{'path': str(bundle/name), 'sha256': hashlib.sha256((bundle/name).read_bytes()).hexdigest(), 'checksum_status': 'AVAILABLE'}} for name in ('config.json', 'result.csv', 'decisions.csv', 'source_samples.csv')]\n (bundle/'manifest.json').write_text(json.dumps({{'status': 'PASS', 'invocation': {{'argv': args}}, 'normalized_config': normalized_config, 'normalized_config_sha256': hashlib.sha256((bundle/'config.json').read_bytes()).hexdigest(), 'result_freshness_metric_status': 'CONFIGURED', 'artifacts': artifacts}}), encoding='utf-8')\nif {mutation_condition}: pathlib.Path(sys.argv[0]).write_text('changed')\nprint(repr(sys.argv[1:]))\nraise SystemExit(7 if {failure_condition} else 0)\n", encoding="utf-8")
    fake_lines = fake.read_text(encoding="utf-8").splitlines()
    fake_lines = [line.replace("deadline_miss_count=1", "deadline_miss_count=6") for line in fake_lines]
    fake_lines = [line.replace("result_freshness_valid_count=8", "result_freshness_valid_count=7").replace("result_freshness_stale_count=1", "result_freshness_stale_count=0").replace("result_freshness_unknown_count=1", "result_freshness_unknown_count=0").replace("result_freshness_evaluated_count=10", "result_freshness_evaluated_count=7").replace("result_freshness_known_count=9", "result_freshness_known_count=7") for line in fake_lines]
    fake_lines[10:11] = [
        " result_rows = '\\n'.join(f'{args[1]}-r1,task-{index},0,{status},{response},source,signal,1,1,CLOCK,5000000,100,CLOCK,SAME_DOMAIN,1000000,1000000,10,VALID,' if status != 'DROPPED_QUEUE_FULL' else f'{args[1]}-r1,task-{index},0,{status},{response},source,signal,1,1,CLOCK,5000000,,,,,,,NOT_EVALUATED,' for index, (status, response) in enumerate(((\"COMPLETED_ON_TIME\", 1000000), (\"LATE\", 2000000), (\"DROPPED_QUEUE_FULL\", \"\"), (\"COMPLETED_ON_TIME\", 1000000), (\"LATE\", 2000000), (\"DROPPED_QUEUE_FULL\", \"\"), (\"COMPLETED_ON_TIME\", 1000000), (\"LATE\", 2000000), (\"DROPPED_QUEUE_FULL\", \"\"), (\"COMPLETED_ON_TIME\", 1000000))))",
        " (bundle/'result.csv').write_text('run_id,task_id,sequence,terminal_status,actual_response_ns,source_id,signal_id,source_sequence,source_timestamp_ns,source_clock_domain_id,result_freshness_limit_ns,result_check_timestamp_ns,result_check_clock_domain_id,clock_comparison_status,configured_clock_offset_uncertainty_ns,freshness_uncertainty_limit_ns,result_age_ns,result_freshness_outcome,result_freshness_reason\\n' + result_rows + '\\n', encoding='utf-8')",
    ]
    fake.write_text("\n".join(fake_lines) + "\n", encoding="utf-8")
    fake_text = fake.read_text(encoding="utf-8")
    fake_text = fake_text.replace(
        "'policy': args[7],",
        "'policy': {'pcas-no-counterfactual': 'pcas', 'pcas-no-risk-gate': 'pcas', 'pcas-no-alternative': 'pcas', 'pcas-no-wait': 'pcas', 'fixed-guard-no-wait': 'fixed-guard'}.get(args[7], args[7]), 'policy_name': args[7], 'policy_intervention': {'pcas-no-counterfactual': 'pcas-no-counterfactual', 'pcas-no-risk-gate': 'pcas-no-risk-gate', 'pcas-no-alternative': 'pcas-no-alternative', 'pcas-no-wait': 'pcas-no-wait', 'fixed-guard-no-wait': 'fixed-guard-no-wait'}.get(args[7], 'none'),",
    )
    fake.write_text(fake_text, encoding="utf-8")
    fake.chmod(0o700)
    binary_hash = hashlib.sha256(fake.read_bytes()).hexdigest()
    bundle_root = root / "bundles"
    def runtime_argv(run_id: str, policy: str, bundle: Path) -> list[str]:
        return [str(fake), run_id, "1", "10", "100", "1", "10", policy, "on", "1000000", "1000000", "--seed", "23", "--admission-mode", "same-release-batch", "--lookahead-ns", "1000000", "--release-jitter-ns", "100000", "--guard-ns", "500000", "--max-defer-ns", "1000000", "--result-freshness-limit-ns", "5000000", "--source-sample-period-ns", "1000000", "--task", "task-0:1:100", "--bundle-output", str(bundle)]
    run_ids = [f"run-{chr(97 + index)}" for index in range(10)]
    runs = []
    for index, run_id in enumerate(run_ids):
        policy = ("edf", "fixed-guard")[index % 2] if index // 2 % 2 == 0 else ("fixed-guard", "edf")[index % 2]
        bundle = root / "evidence" / run_id
        runs.append({"run_id": run_id, "policy_arg": policy, "argv": runtime_argv(run_id, policy, bundle), "bundle_root": str(bundle)})
    argv_template = list(runs[0]["argv"])
    argv_template[1] = "<run-id>"
    argv_template[7] = "<policy>"
    argv_template[argv_template.index("--bundle-output") + 1] = "<bundle-output>"
    controls = {"seed": 23, "workload": {"repetitions": 1, "jobs": 10, "work_iterations": 100, "workers": 1, "queue_capacity": 10, "tracing_enabled": True, "period_ns": 1000000, "relative_deadline_ns": 1000000}, "affinity": [min(os.sched_getaffinity(0))], "environment": {"PATH": "/usr/bin:/bin", "PYTHONPATH": str(TOOLS)}, "budget": {"timeout_seconds": 2}, "freshness": {"limit_ns": 5000000, "source_sample_period_ns": 1000000}}
    denominators = {"deadline_miss_rate": "offered_count", "drop_rate": "offered_count", "completion_rate": "offered_count", "latency": "delivered_valid_completion_count", "freshness_violation_rate": "valid_plus_stale", "freshness_known_coverage": "offered_count"}
    paired_rows = []
    for index in range(5):
        first, second = run_ids[index * 2:index * 2 + 2]
        paired_rows.append({"run_ids": [first, second], "policy_args": ["edf", "fixed-guard"], **controls})
    preregistration = root / "preregistration.json"
    preregistration.write_text(json.dumps({"study_spec": {"policy_order": ["edf", "fixed-guard"], "run_ids": run_ids, "controls": controls, "denominators": denominators, "argv_template": argv_template}}) + "\n", encoding="utf-8")
    manifest = root / "manifest.json"
    manifest.write_text(json.dumps({"schema_version": 1, "mode": "operator-controlled", "binary": sys.executable,
        "binary_sha256": binary_hash, "affinity": [min(os.sched_getaffinity(0))],
        "environment": {"PATH": "/usr/bin:/bin", "PYTHONPATH": str(TOOLS)}, "operator_trust": "trusted operator supplied manifest",
        "cwd": str(root), "preregistration_path": str(preregistration), "preregistration_sha256": hashlib.sha256(preregistration.read_bytes()).hexdigest(), "cpu_frequency_governor": "UNKNOWN",
        "comparison": {"block_id": "block-1", "policies": [{"policy_arg": "edf"}, {"policy_arg": "fixed-guard"}], "controls": controls, "denominators": denominators, "paired_rows": paired_rows},
        "timeout_seconds": 2, "runs": runs}, indent=2) + "\n", encoding="utf-8")
    manifest_data = json.loads(manifest.read_text(encoding="utf-8"))
    manifest_data["binary"] = str(fake)
    manifest.write_text(json.dumps(manifest_data, indent=2) + "\n", encoding="utf-8")
    manifest.chmod(0o600)
    return manifest, root / "evidence", bundle_root


def test_operator_runs_exact_argv_env_and_order(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 0
    evidence = json.loads((output / "evidence.json").read_text(encoding="utf-8"))
    assert [run["run_id"] for run in evidence["runs"]] == [f"run-{chr(97 + index)}" for index in range(10)]
    assert evidence["runs"][0]["argv"][7] == "edf"
    assert "--result-freshness-limit-ns" in evidence["runs"][0]["argv"]
    assert "--source-sample-period-ns" in evidence["runs"][0]["argv"]
    assert "'edf'" in (output / ".run-a.run" / "stdout.log").read_text(encoding="utf-8")
    assert evidence["manifest_sha256"] == hashlib.sha256(manifest.read_bytes()).hexdigest()
    assert (output / "manifest.json").read_bytes() == manifest.read_bytes()
    assert evidence["runs"][0]["requested_affinity"] == evidence["runs"][0]["observed_affinity"]
    assert "STUDY_TOKEN" not in (output / "evidence.json").read_text(encoding="utf-8")


def test_operator_accepts_tagged_pcas_pair_with_identical_controls(
    tmp_path: Path, monkeypatch
) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    policies = ("pcas", "pcas-no-wait")
    for index, run in enumerate(data["runs"]):
        pair_index, arm_index = divmod(index, 2)
        policy = policies[arm_index if pair_index % 2 == 0 else 1 - arm_index]
        run["policy_arg"] = policy
        run["argv"][7] = policy
    data["comparison"]["policies"] = [{"policy_arg": policy} for policy in policies]
    for pair in data["comparison"]["paired_rows"]:
        pair["policy_args"] = list(policies)
    preregistration = Path(data["preregistration_path"])
    preregistration_data = json.loads(preregistration.read_text(encoding="utf-8"))
    preregistration_data["study_spec"]["policy_order"] = list(policies)
    preregistration.write_text(json.dumps(preregistration_data) + "\n", encoding="utf-8")
    data["preregistration_sha256"] = hashlib.sha256(preregistration.read_bytes()).hexdigest()
    manifest.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 0
    evidence = json.loads((output / "evidence.json").read_text(encoding="utf-8"))
    assert {run["argv"][7] for run in evidence["runs"]} == set(policies)


def test_failure_stops_and_records_unattempted(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path, fail=True)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 1
    records = json.loads((output / "evidence.json").read_text(encoding="utf-8"))["runs"]
    assert [record["status"] for record in records] == [0, 7, *(["unattempted"] * 8)]


def test_journal_has_durable_started_and_terminal_rows(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 0
    rows = [json.loads(line) for line in (output / "run-journal.jsonl").read_text(encoding="utf-8").splitlines()]
    assert [row["status"] for row in rows] == [item for index in range(10) for item in ("STARTED", 0)]
    assert (output / "run-journal.jsonl").stat().st_mode & 0o777 == 0o600


def test_missing_metrics_is_not_a_success(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path, missing_metrics=True)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 1
    records = json.loads((output / "evidence.json").read_text(encoding="utf-8"))["runs"]
    assert records[0]["status"] == "metrics_unavailable"
    assert records[0]["metrics"] is None


def test_incomplete_runtime_summary_is_not_a_success(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    fake = Path(json.loads(manifest.read_text(encoding="utf-8"))["binary"])
    fake.write_text(fake.read_text(encoding="utf-8").replace("print('terminal_conservation_count=10', file=sys.stderr)", ""), encoding="utf-8")
    fake.chmod(0o700)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["binary_sha256"] = hashlib.sha256(fake.read_bytes()).hexdigest()
    manifest.write_text(json.dumps(data) + "\n", encoding="utf-8")
    manifest.chmod(0o600)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 1
    record = json.loads((output / "evidence.json").read_text(encoding="utf-8"))["runs"][0]
    assert record["status"] == "metrics_unavailable"
    assert "incomplete" in record["error"]


def test_binary_change_stops_before_next_spawn(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path, mutate_binary=True)
    fake = Path(json.loads(manifest.read_text(encoding="utf-8"))["binary"])
    fake.write_text(fake.read_text(encoding="utf-8").replace("print(repr(sys.argv[1:]))", "if 'mutate' in sys.argv: pathlib.Path(sys.argv[0]).write_text('changed')\nprint(repr(sys.argv[1:]))"), encoding="utf-8")
    fake.chmod(0o700)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["binary_sha256"] = hashlib.sha256(fake.read_bytes()).hexdigest()
    manifest.write_text(json.dumps(data) + "\n", encoding="utf-8")
    manifest.chmod(0o600)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 1
    records = json.loads((output / "evidence.json").read_text(encoding="utf-8"))["runs"]
    assert records[0]["status"] == 0
    assert records[1]["status"] == "integrity_mismatch"
    assert records[2]["status"] == "unattempted"


def test_environment_allowlist_rejects_secret_like_key(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["environment"]["STUDY_TOKEN"] = "secret"
    manifest.write_text(json.dumps(data) + "\n", encoding="utf-8")
    manifest.chmod(0o600)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    with pytest.raises(ValueError, match="allowlisted"):
        execute(manifest, output, "operator-controlled")


def test_host_observation_marks_missing_sysfs_as_unknown(monkeypatch) -> None:
    monkeypatch.setattr(Path, "glob", lambda _self, _pattern: [])
    observation = observe_host((0,))
    assert observation["cpu_frequency_scaling_cur_freq"] == {"_status": "UNKNOWN_NO_FILES"}
    assert observation["cpu_frequency_governors"] == {"_status": "UNKNOWN_NO_FILES"}


def test_lock_contention_and_mode_selection(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    digest = hashlib.sha256(Path(json.loads(manifest.read_text(encoding="utf-8"))["binary"]).read_bytes()).hexdigest()
    with cooperative_lock(digest):
        with pytest.raises(RuntimeError, match="cooperative lock is busy"):
            execute(manifest, output, "operator-controlled")
    with pytest.raises(ValueError, match="operator-controlled"):
        execute(manifest, tmp_path / "strict-output", "strict")


def test_lock_is_persistent_and_never_unlinked(tmp_path: Path, monkeypatch) -> None:
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    digest = "a" * 64
    with cooperative_lock(digest) as lock_path:
        assert lock_path.exists()
        assert lock_path.stat().st_mode & 0o777 == 0o600
    assert lock_path.exists()


def test_manifest_snapshot_is_exact_and_bundle_symlink_is_rejected(tmp_path: Path, monkeypatch) -> None:
    manifest, output, bundles = make_fixture(tmp_path)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    bundles.mkdir()
    (bundles / "run-a").symlink_to(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["runs"][0]["bundle_root"] = str(bundles / "run-a")
    data["runs"][0]["argv"][data["runs"][0]["argv"].index("--bundle-output") + 1] = str(bundles / "run-a")
    manifest.write_text(json.dumps(data) + "\n", encoding="utf-8")
    manifest.chmod(0o600)
    try:
        execute(manifest, output, "operator-controlled")
    except ValueError as error:
        assert "bundle_root" in str(error)
    else:
        raise AssertionError("symlinked bundle root was accepted")


def test_existing_output_root_is_never_overwritten(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    output.mkdir(mode=0o700)
    marker = output / "keep.txt"
    marker.write_text("keep", encoding="utf-8")
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    with pytest.raises(ValueError, match="must not already exist"):
        execute(manifest, output, "operator-controlled")
    assert marker.read_text(encoding="utf-8") == "keep"


def test_timeout_preserves_partial_output_and_stops_later_runs(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    fake = Path(data["binary"])
    fake.write_text(fake.read_text(encoding="utf-8").replace("import hashlib, json, pathlib, sys", "import hashlib, json, pathlib, sys, time\ntime.sleep(5)"), encoding="utf-8")
    fake.chmod(fake.stat().st_mode | stat.S_IXUSR)
    data["binary_sha256"] = hashlib.sha256(fake.read_bytes()).hexdigest()
    data["timeout_seconds"] = 0.1
    data["comparison"]["controls"]["budget"] = {"timeout_seconds": 0.1}
    for pair in data["comparison"]["paired_rows"]:
        pair["budget"] = {"timeout_seconds": 0.1}
    preregistration = Path(data["preregistration_path"])
    preregistration_data = json.loads(preregistration.read_text(encoding="utf-8"))
    preregistration_data["study_spec"]["controls"]["budget"] = {"timeout_seconds": 0.1}
    preregistration.write_text(json.dumps(preregistration_data) + "\n", encoding="utf-8")
    data["preregistration_sha256"] = hashlib.sha256(preregistration.read_bytes()).hexdigest()
    manifest.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    assert execute(manifest, output, "operator-controlled") == 1
    records = json.loads((output / "evidence.json").read_text(encoding="utf-8"))["runs"]
    assert [record["status"] for record in records] == ["timeout", *(["unattempted"] * 9)]
    assert (output / ".run-a.run" / "stdout.log").exists()


def test_cli_help_and_invalid_mode() -> None:
    script = TOOLS / "operator_study.py"
    help_result = subprocess.run((sys.executable, str(script), "--help"), capture_output=True, text=True, check=False)
    invalid_result = subprocess.run((sys.executable, str(script), "--mode", "strict", "--manifest", "x", "--output-root", "y"), capture_output=True, text=True, check=False)
    assert help_result.returncode == 0
    assert invalid_result.returncode == 2


def test_cli_positive_fake_path(tmp_path: Path) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    environment = dict(os.environ)
    environment["XDG_RUNTIME_DIR"] = str(tmp_path)
    result = subprocess.run((sys.executable, str(TOOLS / "operator_study.py"), "--mode", "operator-controlled", "--manifest", str(manifest), "--output-root", str(output)), env=environment, capture_output=True, text=True, check=False)
    assert result.returncode == 0
    metrics = json.loads((output / "evidence.json").read_text(encoding="utf-8"))["runs"][0]["metrics"]
    assert metrics["offered_count"] == 10
    assert metrics["delivered_valid_completion_count"] == 7
    assert metrics["drop_count"] == 3
    assert metrics["latency_samples_ms"] == [1.0, 2.0, 1.0, 2.0, 1.0, 2.0, 1.0]


def test_dropped_latency_row_is_excluded_and_zero_valid_is_unavailable(tmp_path: Path) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    monkeypatch = pytest.MonkeyPatch()
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 0
    metrics = json.loads((output / "evidence.json").read_text(encoding="utf-8"))["runs"][0]["metrics"]
    assert metrics["latency_samples_ms"] == [1.0, 2.0, 1.0, 2.0, 1.0, 2.0, 1.0]
    assert metrics["latency_samples_ms_count"] == metrics["delivered_valid_completion_count"] == 7
    monkeypatch.undo()


def test_contradictory_freshness_denominators_rejected(tmp_path: Path) -> None:
    bundle = tmp_path / "bundle"
    bundle.mkdir(mode=0o700)
    for name in ("config.json", "decisions.csv", "source_samples.csv"):
        path = bundle / name
        path.write_text("{}\n", encoding="utf-8")
        path.chmod(0o600)
    (bundle / "result.csv").write_text("run_id,task_id,sequence,terminal_status,actual_response_ns,source_id,signal_id,source_sequence,source_timestamp_ns,source_clock_domain_id,result_freshness_limit_ns,result_check_timestamp_ns,result_check_clock_domain_id,clock_comparison_status,configured_clock_offset_uncertainty_ns,freshness_uncertainty_limit_ns,result_age_ns,result_freshness_outcome,result_freshness_reason\nr1,task,0,COMPLETED_ON_TIME,1000000,source,signal,1,1,CLOCK,5000000,100,CLOCK,SAME_DOMAIN,1000000,1000000,10,VALID,\nr1,task,1,DROPPED_RESULT_CLOCK_UNKNOWN,,source,signal,1,1,CLOCK,5000000,100,OTHER,INCOMPARABLE,1000000,1000000,10,UNKNOWN,CLOCK_DOMAIN_INCOMPARABLE\n", encoding="utf-8")
    artifacts = [{"path": str(bundle / name), "sha256": hashlib.sha256((bundle / name).read_bytes()).hexdigest(), "checksum_status": "AVAILABLE"} for name in ("config.json", "result.csv", "decisions.csv", "source_samples.csv")]
    (bundle / "manifest.json").write_text(json.dumps({"status": "PASS", "artifacts": artifacts}), encoding="utf-8")
    (bundle / "manifest.json").chmod(0o600)
    (bundle / "result.csv").chmod(0o600)
    stderr = tmp_path / "stderr"
    stderr.write_text("\n".join(("offered_count=2", "deadline_miss_count=1", "dropped_count=1", "completed_on_time_count=1", "late_count=0", "expired_before_work_count=0", "expired_after_work_count=0", "unfinished_after_drain_count=0", "result_freshness_valid_count=1", "result_freshness_stale_count=0", "result_freshness_unknown_count=1", "result_freshness_evaluated_count=2", "result_freshness_known_count=0", "terminal_conservation_count=2")) + "\n", encoding="utf-8")
    metrics, error = validate_metrics(bundle, stderr, 0.0)
    assert metrics is None
    assert error is not None and "known count" in error


def test_pair_mismatch_rejected_before_output_creation(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["comparison"]["paired_rows"][0]["policy_args"] = ["edf", "other"]
    manifest.write_text(json.dumps(data) + "\n", encoding="utf-8")
    manifest.chmod(0o600)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    with pytest.raises(ValueError, match="policy_args"):
        execute(manifest, output, "operator-controlled")
    assert not output.exists()


def test_bundle_affinity_mismatch_is_invalid_not_fabricated(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    fake = Path(json.loads(manifest.read_text(encoding="utf-8"))["binary"])
    fake.write_text(fake.read_text(encoding="utf-8").replace("'observed_cpu_list': '0'", "'observed_cpu_list': '1'"), encoding="utf-8")
    fake.chmod(0o700)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["binary_sha256"] = hashlib.sha256(fake.read_bytes()).hexdigest()
    manifest.write_text(json.dumps(data) + "\n", encoding="utf-8")
    manifest.chmod(0o600)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 1
    record = json.loads((output / "evidence.json").read_text(encoding="utf-8"))["runs"][0]
    assert record["status"] == "affinity_invalid"
    assert record["metrics"]["offered_count"] == 10


def test_runner_crash_persists_unknown_and_planned_counts(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    def crash(*_args, **_kwargs):
        raise RuntimeError("simulated runner crash")
    monkeypatch.setattr(operator_study, "run_one", crash)
    assert execute(manifest, output, "operator-controlled") == 1
    evidence = json.loads((output / "evidence.json").read_text(encoding="utf-8"))
    assert evidence["planned_count"] == 10
    assert evidence["launched_count"] == 1
    assert evidence["runs"][0]["status"] == "UNKNOWN"


@pytest.mark.parametrize(
    ("mutation", "message"),
    (
        (lambda data: data["comparison"]["paired_rows"].__setitem__(1, {**data["comparison"]["paired_rows"][1], "run_ids": ["run-a", "run-d"]}), "exactly once"),
        (lambda data: data["comparison"]["paired_rows"].__setitem__(1, {**data["comparison"]["paired_rows"][1], "run_ids": ["unknown", "run-d"]}), "exactly once"),
        (lambda data: (data["runs"][2].update(policy_arg="edf"), data["runs"][2]["argv"].__setitem__(7, "edf")), "counterbalanced"),
        (lambda data: data["comparison"]["paired_rows"][0].pop("freshness"), "freshness"),
        (lambda data: data["runs"][3]["argv"].__setitem__(data["runs"][3]["argv"].index("--seed") + 1, "99"), "--seed"),
    ),
)
def test_manifest_rejects_adversarial_pair_bindings(tmp_path: Path, mutation, message: str) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    mutation(data)
    with pytest.raises(ValueError, match=message):
        operator_study.parse_manifest(json.dumps(data).encode())


def test_execution_follows_flattened_pair_bindings(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["runs"] = [data["runs"][0], data["runs"][2], data["runs"][1], data["runs"][3], *data["runs"][4:]]
    manifest.write_text(json.dumps(data) + "\n", encoding="utf-8")
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 0
    evidence = json.loads((output / "evidence.json").read_text(encoding="utf-8"))
    assert [run["run_id"] for run in evidence["runs"]] == [f"run-{chr(97 + index)}" for index in range(10)]


def test_policy_must_be_at_runtime_argv_position_seven(tmp_path: Path) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["runs"][0]["argv"][2], data["runs"][0]["argv"][7] = data["runs"][0]["argv"][7], data["runs"][0]["argv"][2]
    with pytest.raises(ValueError, match="argv position 7"):
        operator_study.parse_manifest(json.dumps(data).encode())


def test_pcas_runtime_flags_are_allowlisted(tmp_path: Path) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    for run in data["runs"]:
        run["argv"] += ["--pcas-budget", "3", "--pcas-prediction-step-budget", "10000", "--pcas-stale-after-ns", "1000000", "--pcas-confidence-milli", "1000"]
    operator_study.parse_manifest(json.dumps(data).encode())


def test_freshness_metadata_without_runtime_flags_is_rejected(tmp_path: Path) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    for run in data["runs"]:
        run["argv"] = run["argv"][:11] + ["--seed", "23", "--bundle-output", run["bundle_root"]]
    with pytest.raises(ValueError, match="runtime freshness"):
        operator_study.parse_manifest(json.dumps(data).encode())


@pytest.mark.parametrize(
    ("field", "value"),
    (("seed", 99), ("workload", {"repetitions": 1, "jobs": 11, "work_iterations": 100, "workers": 1, "queue_capacity": 10, "tracing_enabled": True, "period_ns": 1000000, "relative_deadline_ns": 1000000}), ("affinity", [1]), ("environment", {"PATH": "/bad", "PYTHONPATH": str(TOOLS)}), ("budget", {"timeout_seconds": 99})),
)
def test_pair_controls_must_match_canonical_top_level_controls(tmp_path: Path, field: str, value: object) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    for pair in data["comparison"]["paired_rows"]:
        pair[field] = value
    with pytest.raises(ValueError, match="canonical controls"):
        operator_study.parse_manifest(json.dumps(data).encode())


def test_missing_seed_is_rejected(tmp_path: Path) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    for run in data["runs"]:
        run["argv"] = [arg for arg in run["argv"] if arg not in ("--seed", "23")]
    with pytest.raises(ValueError, match="--seed"):
        operator_study.parse_manifest(json.dumps(data).encode())


def test_malformed_runtime_positional_argument_is_rejected(tmp_path: Path) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["runs"][0]["argv"][3] = "not-a-number"
    with pytest.raises(ValueError, match="positional"):
        operator_study.parse_manifest(json.dumps(data).encode())


def test_fixed_guard_requires_complete_release_options(tmp_path: Path) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    for run in data["runs"]:
        run["argv"] = [arg for arg in run["argv"] if arg not in ("--admission-mode", "same-release-batch")]
    with pytest.raises(ValueError, match="fixed-guard release options"):
        operator_study.parse_manifest(json.dumps(data).encode())


@pytest.mark.parametrize("flag", ("--lookahead-ns", "--release-jitter-ns", "--guard-ns", "--max-defer-ns"))
def test_fixed_guard_release_intervals_accept_runtime_maximum(tmp_path: Path, flag: str) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    for run in data["runs"]:
        argv = run["argv"]
        argv[argv.index(flag) + 1] = "3600000000000"
        if flag == "--guard-ns":
            argv[argv.index("--lookahead-ns") + 1] = "3600000000000"
    operator_study.parse_manifest(json.dumps(data).encode())


@pytest.mark.parametrize("flag", ("--lookahead-ns", "--release-jitter-ns", "--guard-ns", "--max-defer-ns"))
def test_fixed_guard_release_intervals_reject_values_above_runtime_maximum(tmp_path: Path, flag: str) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    for run in data["runs"]:
        argv = run["argv"]
        argv[argv.index(flag) + 1] = "3600000000001"
        if flag == "--guard-ns":
            argv[argv.index("--lookahead-ns") + 1] = "3600000000001"
    with pytest.raises(ValueError, match="fixed-guard release options exceed runtime limit"):
        operator_study.parse_manifest(json.dumps(data).encode())


def test_preregistration_must_bind_normalized_runtime_argv(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    preregistration = Path(json.loads(manifest.read_text(encoding="utf-8"))["preregistration_path"])
    preregistration_data = json.loads(preregistration.read_text(encoding="utf-8"))
    del preregistration_data["study_spec"]["argv_template"]
    preregistration.write_text(json.dumps(preregistration_data) + "\n", encoding="utf-8")
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["preregistration_sha256"] = hashlib.sha256(preregistration.read_bytes()).hexdigest()
    manifest.write_text(json.dumps(data) + "\n", encoding="utf-8")
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    with pytest.raises(RuntimeError, match="study_spec"):
        execute(manifest, output, "operator-controlled")


def test_arm_metadata_must_match_canonical_controls(tmp_path: Path) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    controls = data["comparison"]["controls"]
    for pair in data["comparison"]["paired_rows"]:
        pair["arms"] = [
            {"run_id": pair["run_ids"][0], "policy_arg": "edf", **controls},
            {"run_id": pair["run_ids"][1], "policy_arg": "fixed-guard", **controls},
        ]
        pair["arms"][0]["seed"] = 999
        pair["arms"][1]["seed"] = 999
    with pytest.raises(ValueError, match="canonical controls"):
        operator_study.parse_manifest(json.dumps(data).encode())


def test_less_than_five_pairs_is_rejected(tmp_path: Path) -> None:
    manifest, _, _ = make_fixture(tmp_path)
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["comparison"]["paired_rows"].pop()
    data["runs"] = data["runs"][:-2]
    data["preregistration_path"] = str(tmp_path / "preregistration.json")
    with pytest.raises(ValueError, match="five paired rows"):
        operator_study.parse_manifest(json.dumps(data).encode())


def test_preregistration_requires_six_nonempty_denominators(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    preregistration = Path(json.loads(manifest.read_text(encoding="utf-8"))["preregistration_path"])
    preregistration.write_text(json.dumps({"study_spec": {"policy_order": ["edf", "fixed-guard"], "run_ids": [], "controls": {}, "denominators": {}}}) + "\n", encoding="utf-8")
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["preregistration_sha256"] = hashlib.sha256(preregistration.read_bytes()).hexdigest()
    manifest.write_text(json.dumps(data) + "\n", encoding="utf-8")
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    with pytest.raises(RuntimeError, match="six denominator"):
        execute(manifest, output, "operator-controlled")


def test_preregistration_must_bind_controls_and_order(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    preregistration = Path(json.loads(manifest.read_text(encoding="utf-8"))["preregistration_path"])
    preregistration_data = json.loads(preregistration.read_text(encoding="utf-8"))
    preregistration_data["study_spec"]["run_ids"] = list(reversed(preregistration_data["study_spec"]["run_ids"]))
    preregistration.write_text(json.dumps(preregistration_data) + "\n", encoding="utf-8")
    data = json.loads(manifest.read_text(encoding="utf-8"))
    data["preregistration_sha256"] = hashlib.sha256(preregistration.read_bytes()).hexdigest()
    manifest.write_text(json.dumps(data) + "\n", encoding="utf-8")
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    with pytest.raises(RuntimeError, match="study_spec"):
        execute(manifest, output, "operator-controlled")


def test_bundle_actual_argv_mismatch_is_rejected(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 0
    evidence = json.loads((output / "evidence.json").read_text(encoding="utf-8"))
    record = evidence["runs"][0]
    bundle = Path(record["bundle_root"])
    bundle_manifest = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
    bundle_manifest["invocation"]["argv"][7] = "static-priority"
    (bundle / "manifest.json").write_text(json.dumps(bundle_manifest), encoding="utf-8")
    valid, error = operator_study_support.bundle_invocation_and_config(bundle, record["argv"])
    assert not valid
    assert "invocation.argv" in error


def test_bundle_config_freshness_mismatch_is_rejected(tmp_path: Path, monkeypatch) -> None:
    manifest, output, _ = make_fixture(tmp_path)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 0
    record = json.loads((output / "evidence.json").read_text(encoding="utf-8"))["runs"][0]
    bundle = Path(record["bundle_root"])
    bundle_config = json.loads((bundle / "config.json").read_text(encoding="utf-8"))
    bundle_config["result_freshness_limit_ns"] = 9999999
    (bundle / "config.json").write_text(json.dumps(bundle_config) + "\n", encoding="utf-8")
    bundle_manifest = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
    bundle_manifest["normalized_config"] = bundle_config
    bundle_manifest["normalized_config_sha256"] = hashlib.sha256(
        (bundle / "config.json").read_bytes()
    ).hexdigest()
    (bundle / "manifest.json").write_text(json.dumps(bundle_manifest), encoding="utf-8")
    valid, error = operator_study_support.bundle_invocation_and_config(bundle, record["argv"])
    assert not valid
    assert "freshness config" in error


def _bind_policy_identity(bundle: Path, argv: list[str], *, policy: str, policy_name: str | None, intervention: str | None) -> None:
    config_path = bundle / "config.json"
    config = json.loads(config_path.read_text(encoding="utf-8"))
    config["policy"] = policy
    if policy_name is None:
        config.pop("policy_name", None)
    else:
        config["policy_name"] = policy_name
    if intervention is None:
        config.pop("policy_intervention", None)
    else:
        config["policy_intervention"] = intervention
    config_path.write_text(json.dumps(config) + "\n", encoding="utf-8")
    manifest_path = bundle / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    manifest["invocation"]["argv"] = argv
    manifest["normalized_config"] = config
    manifest["normalized_config_sha256"] = hashlib.sha256(config_path.read_bytes()).hexdigest()
    manifest_path.write_text(json.dumps(manifest) + "\n", encoding="utf-8")


@pytest.mark.parametrize(
    ("alias", "base", "intervention"),
    (
        ("pcas-no-counterfactual", "pcas", "pcas-no-counterfactual"),
        ("pcas-no-risk-gate", "pcas", "pcas-no-risk-gate"),
        ("pcas-no-alternative", "pcas", "pcas-no-alternative"),
        ("pcas-no-wait", "pcas", "pcas-no-wait"),
        ("fixed-guard-no-wait", "fixed-guard", "fixed-guard-no-wait"),
    ),
)
def test_bundle_policy_alias_requires_exact_identity(
    tmp_path: Path, monkeypatch, alias: str, base: str, intervention: str
) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    argv = list(record["argv"])
    argv[7] = alias
    _bind_policy_identity(bundle, argv, policy=base, policy_name=alias, intervention=intervention)
    valid, error = operator_study_support.bundle_invocation_and_config(bundle, argv)
    assert valid
    assert error == ""


def test_bundle_policy_alias_rejects_forged_identity(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    argv = list(record["argv"])
    argv[7] = "pcas-no-counterfactual"
    _bind_policy_identity(bundle, argv, policy="fixed-guard", policy_name=argv[7], intervention="pcas-no-counterfactual")
    valid, error = operator_study_support.bundle_invocation_and_config(bundle, argv)
    assert not valid
    assert "base policy" in error

    _bind_policy_identity(bundle, argv, policy="pcas", policy_name="pcas-no-wait", intervention="pcas-no-counterfactual")
    valid, error = operator_study_support.bundle_invocation_and_config(bundle, argv)
    assert not valid
    assert "policy_name" in error

    _bind_policy_identity(bundle, argv, policy="pcas", policy_name=argv[7], intervention="pcas-no-wait")
    valid, error = operator_study_support.bundle_invocation_and_config(bundle, argv)
    assert not valid
    assert "intervention" in error


def test_bundle_policy_alias_rejects_unknown_name_even_when_argv_matches(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    argv = list(record["argv"])
    argv[7] = "pcas-no-unknown"
    _bind_policy_identity(bundle, argv, policy="pcas", policy_name=argv[7], intervention="pcas-no-unknown")
    valid, error = operator_study_support.bundle_invocation_and_config(bundle, argv)
    assert not valid
    assert "unsupported policy" in error


def test_bundle_policy_legacy_config_requires_canonical_base_match(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    argv = list(record["argv"])
    argv[7] = "pcas"
    _bind_policy_identity(bundle, argv, policy="pcas", policy_name=None, intervention=None)
    valid, error = operator_study_support.bundle_invocation_and_config(bundle, argv)
    assert valid
    assert error == ""

    _bind_policy_identity(bundle, argv, policy="fixed-guard", policy_name=None, intervention=None)
    valid, error = operator_study_support.bundle_invocation_and_config(bundle, argv)
    assert not valid
    assert "policy" in error


def test_real_runtime_bundle_binds_invocation_and_freshness() -> None:
    evidence_path = os.environ.get("SDV_OPERATOR_REAL_QA_ROOT")
    if evidence_path is None:
        pytest.skip("real runtime QA evidence path was not supplied")
    root = Path(evidence_path)
    if not root.is_dir():
        pytest.skip("real runtime QA evidence is unavailable")
    study_manifest = json.loads((root / "manifest.json").read_text(encoding="utf-8"))
    run = next(run for run in study_manifest["runs"] if run["run_id"] == "guard-run")
    bundle = root / "guard-run"
    valid, error = operator_study_support.bundle_invocation_and_config(bundle, run["argv"])
    assert valid
    metrics, error = operator_study_support.validate_metrics(bundle, root / ".guard-run.run" / "stderr.log", 0.0)
    assert error is None
    assert metrics is not None
    assert metrics["freshness_valid_count"] == 6


def _executed_bundle(tmp_path: Path, monkeypatch) -> tuple[dict[str, object], Path]:
    manifest, output, _ = make_fixture(tmp_path)
    monkeypatch.setenv("XDG_RUNTIME_DIR", str(tmp_path))
    assert execute(manifest, output, "operator-controlled") == 0
    record = json.loads((output / "evidence.json").read_text(encoding="utf-8"))["runs"][0]
    return record, Path(record["bundle_root"])


def _refresh_artifact_hash(bundle: Path, name: str) -> None:
    manifest_path = bundle / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    artifact = next(item for item in manifest["artifacts"] if Path(item["path"]).name == name)
    artifact["sha256"] = hashlib.sha256((bundle / name).read_bytes()).hexdigest()
    manifest_path.write_text(json.dumps(manifest), encoding="utf-8")


def _add_pcas_sidecar(bundle: Path) -> None:
    sidecar = bundle / "decisions.pcas.v1.csv"
    sidecar.write_text(operator_study_support.PCAS_V1_HEADER + "\n", encoding="utf-8")
    sidecar.chmod(0o600)
    manifest_path = bundle / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    manifest["artifacts"].append({
        "path": str(sidecar),
        "schema": "decisions.pcas.v1",
        "sha256": hashlib.sha256(sidecar.read_bytes()).hexdigest(),
        "checksum_status": "AVAILABLE",
    })
    manifest_path.write_text(json.dumps(manifest), encoding="utf-8")


def _add_pcas_v2_sidecar(bundle: Path) -> None:
    sidecar = bundle / "decisions.pcas.v2.csv"
    sidecar.write_text(operator_study_support.PCAS_V2_HEADER + "\n", encoding="utf-8")
    sidecar.chmod(0o600)
    manifest_path = bundle / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    manifest["artifacts"].append({
        "path": str(sidecar),
        "schema": "decisions.pcas.v2",
        "sha256": hashlib.sha256(sidecar.read_bytes()).hexdigest(),
        "checksum_status": "AVAILABLE",
    })
    manifest_path.write_text(json.dumps(manifest), encoding="utf-8")


def test_valid_pcas_sidecar_is_accepted(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    _add_pcas_sidecar(bundle)
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert error is None
    assert metrics is not None


def test_valid_pcas_v2_sidecar_is_accepted(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    _add_pcas_v2_sidecar(bundle)
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert error is None
    assert metrics is not None


def test_saved_r14_v1_bundle_is_accepted_read_only() -> None:
    bundle_path = os.environ.get("R14_PCAS_V1_BUNDLE")
    if bundle_path is None:
        pytest.skip("saved R14 v1 bundle path was not supplied")
    bundle = Path(bundle_path)
    if not bundle.is_dir():
        pytest.skip("saved R14 v1 bundle is not present")
    manifest = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
    operator_study_support._verify_artifact_hashes(bundle, manifest)
    with (bundle / "decisions.pcas.v1.csv").open(
        encoding="utf-8", newline=""
    ) as sidecar:
        assert sidecar.readline().rstrip("\r\n") == operator_study_support.PCAS_V1_HEADER


def test_pcas_v1_and_v2_union_is_rejected(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    _add_pcas_sidecar(bundle)
    manifest_path = bundle / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    sidecar = bundle / "decisions.pcas.v2.csv"
    sidecar.write_text(operator_study_support.PCAS_V2_HEADER + "\n", encoding="utf-8")
    sidecar.chmod(0o600)
    manifest["artifacts"].append({
        "path": str(sidecar),
        "schema": "decisions.pcas.v2",
        "sha256": hashlib.sha256(sidecar.read_bytes()).hexdigest(),
        "checksum_status": "AVAILABLE",
    })
    manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert metrics is None
    assert error is not None and "multiple PCAS sidecar versions" in error


def test_pcas_version_name_schema_mismatch_is_rejected(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    _add_pcas_v2_sidecar(bundle)
    manifest_path = bundle / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    artifact = next(item for item in manifest["artifacts"] if item.get("schema") == "decisions.pcas.v2")
    artifact["schema"] = "decisions.pcas.v1"
    manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert metrics is None
    assert error is not None and "invalid schema" in error


def test_declared_pcas_sidecar_must_exist(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    _add_pcas_sidecar(bundle)
    (bundle / "decisions.pcas.v1.csv").unlink()
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert metrics is None
    assert error is not None and "decisions.pcas.v1.csv" in error


def test_pcas_sidecar_path_and_schema_are_strict(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    _add_pcas_sidecar(bundle)
    manifest_path = bundle / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    sidecar = next(item for item in manifest["artifacts"] if item.get("schema") == "decisions.pcas.v1")
    sidecar["path"] = str(bundle.parent / "forged-decisions.pcas.v1.csv")
    manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert metrics is None
    assert error is not None and "unique bundle artifact" in error


def test_pcas_sidecar_schema_header_is_strict(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    _add_pcas_sidecar(bundle)
    sidecar = bundle / "decisions.pcas.v1.csv"
    sidecar.write_text("wrong,header\n", encoding="utf-8")
    sidecar.chmod(0o600)
    manifest_path = bundle / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    artifact = next(item for item in manifest["artifacts"] if item.get("schema") == "decisions.pcas.v1")
    artifact["sha256"] = hashlib.sha256(sidecar.read_bytes()).hexdigest()
    manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert metrics is None
    assert error is not None and "invalid schema header" in error


def test_tampered_pcas_sidecar_hash_is_rejected(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    _add_pcas_sidecar(bundle)
    sidecar = bundle / "decisions.pcas.v1.csv"
    sidecar.write_text("forged\n", encoding="utf-8")
    sidecar.chmod(0o600)
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert metrics is None
    assert error is not None and "sha256" in error


def test_altered_raw_artifact_hash_is_rejected(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    (bundle / "decisions.csv").write_text("altered\n", encoding="utf-8")
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert metrics is None
    assert error is not None and "sha256" in error


def test_duplicate_result_identity_is_rejected(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    result = (bundle / "result.csv").read_text(encoding="utf-8").splitlines()
    result[-1] = result[-2]
    (bundle / "result.csv").write_text("\n".join(result) + "\n", encoding="utf-8")
    _refresh_artifact_hash(bundle, "result.csv")
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert metrics is None
    assert error is not None and "duplicate" in error


def test_missing_result_identity_is_rejected(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    result = (bundle / "result.csv").read_text(encoding="utf-8").splitlines()
    (bundle / "result.csv").write_text("\n".join(result[:-1]) + "\n", encoding="utf-8")
    _refresh_artifact_hash(bundle, "result.csv")
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert metrics is None
    assert error is not None and "row count" in error


def test_non_pass_bundle_is_rejected(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    manifest_path = bundle / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    manifest["status"] = "FAIL"
    manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
    metrics, error = validate_metrics(bundle, Path(record["stderr"]), 0.0)
    assert metrics is None
    assert error is not None and "PASS" in error


def test_deadline_miss_count_must_match_non_completed_terminal_rows(tmp_path: Path, monkeypatch) -> None:
    record, bundle = _executed_bundle(tmp_path, monkeypatch)
    stderr_path = Path(record["stderr"])
    stderr_path.write_text(
        stderr_path.read_text(encoding="utf-8").replace("deadline_miss_count=6", "deadline_miss_count=10"),
        encoding="utf-8",
    )
    metrics, error = validate_metrics(bundle, stderr_path, 0.0)
    assert metrics is None
    assert error is not None and "non-completed terminal rows" in error
