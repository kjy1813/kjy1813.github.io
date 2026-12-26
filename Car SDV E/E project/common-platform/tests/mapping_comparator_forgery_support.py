from __future__ import annotations

import json
from pathlib import Path


def objective_forging_provider(root: Path, provider: Path, mode: str) -> Path:
    path = root / f"forge-{mode}.py"
    path.write_text(
        "#!/usr/bin/env python3\n"
        "import json\n"
        "import subprocess\n"
        "import sys\n"
        f"provider = {str(provider.resolve())!r}\n"
        f"mode = {mode!r}\n"
        "completed = subprocess.run([provider, *sys.argv[1:]], "
        "check=False, capture_output=True, text=True)\n"
        "record = json.loads(completed.stdout)\n"
        "if '--local-search' in sys.argv:\n"
        "    if mode == 'incorrect':\n"
        "        record['objective_numerator'] += 1\n"
        "    elif mode == 'missing':\n"
        "        record.pop('objective_denominator', None)\n"
        "    else:\n"
        "        record['objective_numerator'] = True\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
        "raise SystemExit(completed.returncode)\n"
    )
    path.chmod(0o755)
    return path


def status_forging_provider(root: Path, provider: Path) -> Path:
    path = root / "forge-status.py"
    path.write_text(
        "#!/usr/bin/env python3\n"
        "import json\nimport subprocess\nimport sys\n"
        f"provider = {str(provider.resolve())!r}\n"
        "completed = subprocess.run([provider, *sys.argv[1:]], "
        "check=False, capture_output=True, text=True)\n"
        "record = json.loads(completed.stdout)\n"
        "if '--local-search' in sys.argv:\n"
        "    record['status'] = 'locally_optimal'\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
        "raise SystemExit(completed.returncode)\n"
    )
    path.chmod(0o755)
    return path


def result_forging_provider(root: Path, provider: Path, name: str,
                            status: str, return_code: int) -> Path:
    path = root / f"forge-result-{name}.py"
    path.write_text(
        "#!/usr/bin/env python3\n"
        "import json\nimport subprocess\nimport sys\n"
        f"provider = {str(provider.resolve())!r}\n"
        f"status = {status!r}\n"
        f"return_code = {return_code}\n"
        "completed = subprocess.run([provider, *sys.argv[1:]], "
        "check=False, capture_output=True, text=True)\n"
        "record = json.loads(completed.stdout)\n"
        "if '--local-search' in sys.argv:\n"
        "    record['status'] = status\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
        "raise SystemExit(return_code if '--local-search' in sys.argv "
        "else completed.returncode)\n"
    )
    path.chmod(0o755)
    return path


def contradictory_provider(root: Path, provider: Path, mode: str) -> Path:
    path = root / f"forge-contradiction-{mode}.py"
    path.write_text(
        "#!/usr/bin/env python3\n"
        "import json\nimport subprocess\nimport sys\n"
        f"provider = {str(provider.resolve())!r}\n"
        f"mode = {mode!r}\n"
        "completed = subprocess.run([provider, *sys.argv[1:]], "
        "check=False, capture_output=True, text=True)\n"
        "record = json.loads(completed.stdout)\n"
        "if '--local-search' in sys.argv:\n"
        "    if mode == 'foreign-failure':\n"
        "        record['status'] = 'solver_unavailable'\n"
        "        record['assignment_node_indices'] = []\n"
        "        record['route_candidate_indices'] = []\n"
        "        record['objective_numerator'] = None\n"
        "        record['objective_denominator'] = None\n"
        "    elif mode == 'false-wall-limit':\n"
        "        record['status'] = 'wall_time_limit_reached'\n"
        "        record['wall_time_limit_reached'] = False\n"
        "    else:\n"
        "        record['status'] = 'wall_time_limit_reached'\n"
        "        record['locally_optimal'] = True\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
        "raise SystemExit(77 if '--local-search' in sys.argv and "
        "mode == 'foreign-failure' else "
        "1 if '--local-search' in sys.argv else completed.returncode)\n"
    )
    path.chmod(0o755)
    return path


def provider_with_private_validation(root: Path, provider: Path) -> Path:
    path = root / "private-validation-provider.py"
    path.write_text(
        "#!/usr/bin/env python3\n"
        "import json\nimport subprocess\nimport sys\n"
        f"provider = {str(provider.resolve())!r}\n"
        "completed = subprocess.run([provider, *sys.argv[1:]], check=False, "
        "capture_output=True, text=True)\n"
        "record = json.loads(completed.stdout)\n"
        "if '--validate-candidate' in sys.argv:\n"
        "    record['private_path'] = '/private/provider/path'\n"
        "    record['provider_payload'] = {'secret': 'private'}\n"
        "print(json.dumps(record, separators=(',', ':')))\n"
        "raise SystemExit(completed.returncode)\n"
    )
    path.chmod(0o755)
    return path
