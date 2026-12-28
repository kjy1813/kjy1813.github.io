from __future__ import annotations

import json

from mapping_comparator_process import ComparatorProcessError, Record
from mapping_milp_model import JsonValue


def decode_supervisor(stdout: str) -> Record:
    try:
        decoded: JsonValue = json.loads(stdout)
    except json.JSONDecodeError as error:
        raise ComparatorProcessError(
            detail="supervisor returned invalid JSON") from error
    if not isinstance(decoded, dict):
        raise ComparatorProcessError(detail="supervisor result must be an object")
    return decoded


def supervisor_record_valid(record: Record) -> bool:
    child_return_code = record.get("child_return_code")
    child_command = record.get("child_command")
    method_status = record.get("method_status")
    return (
        record.get("schema_version") == 3
        and record.get("record_type") == "mapping_comparator_result"
        and isinstance(record.get("eligibility"), str)
        and isinstance(record.get("method"), str)
        and isinstance(record.get("artifact"), dict)
        and (child_return_code is None or type(child_return_code) is int)
        and (method_status is None or isinstance(method_status, str))
        and (child_command is None or isinstance(child_command, list)
             and all(isinstance(argument, str) for argument in child_command))
    )
