"""Versioned JSON Lines service over stdin/stdout; no network listener."""

import argparse
import json
import sys
from typing import IO

from emu98_agent.client import AgentError, Calculator, object_record

MAX_REQUEST = 32768


def respond(calc: Calculator, raw: str) -> dict[str, object]:
    request_id: object = None
    try:
        request = object_record(json.loads(raw))
        request_id = request.get("id")
        if not (
            (type(request_id) is int and -(2**53 - 1) <= request_id <= 2**53 - 1)
            or (isinstance(request_id, str) and 0 < len(request_id) <= 128)
        ):
            request_id = None
            raise AgentError("Expected an integer or string request id")
        if set(request) - {"id", "method", "params"}:
            raise AgentError("Unknown request fields")
        method = request.get("method")
        if not isinstance(method, str) or len(method) > 128:
            raise AgentError("Invalid method")
        params = object_record(request.get("params", {}))
        return {"id": request_id, "result": calc.call(method, params)}
    except (AgentError, ValueError, OSError, RecursionError) as exc:
        code = "guest_fault" if isinstance(exc, AgentError) and exc.faulted else "request_error"
        return {"id": request_id, "error": {"code": code, "message": str(exc)}}


def serve(calc: Calculator, source: IO[str], output: IO[str]) -> None:
    while True:
        raw = source.readline(MAX_REQUEST + 1)
        if not raw:
            return
        if len(raw) > MAX_REQUEST:
            while raw and not raw.endswith("\n"):
                raw = source.readline(MAX_REQUEST + 1)
            response: dict[str, object] = {
                "id": None,
                "error": {"message": "Request exceeds limit"},
            }
        else:
            response = respond(calc, raw)
        output.write(json.dumps(response, ensure_ascii=True, allow_nan=False) + "\n")
        output.flush()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rom", required=True)
    parser.add_argument("--exe", default="emu98-cli")
    parser.add_argument("--model")
    parser.add_argument("--virtual-unit", action="store_true")
    parser.add_argument("--port-q", metavar="Q2Q1Q0")
    parser.add_argument("--research-giii", action="store_true")
    parser.add_argument("--nor-timed", action="store_true")
    parser.add_argument("--strict-mmio", action="store_true")
    sd = parser.add_mutually_exclusive_group()
    sd.add_argument("--sd")
    sd.add_argument("--sd-empty", action="store_true")
    sd.add_argument("--sd-file")
    sd.add_argument("--sd-file-ro")
    args = parser.parse_args()
    try:
        with Calculator(
            args.rom,
            executable=args.exe,
            model=args.model,
            virtual_unit=args.virtual_unit,
            port_q=args.port_q,
            research_giii=args.research_giii,
            timed_nor=args.nor_timed,
            strict_mmio=args.strict_mmio,
            sd_image=args.sd,
            sd_empty=args.sd_empty,
            sd_file=args.sd_file or args.sd_file_ro,
            sd_file_writable=args.sd_file is not None,
        ) as calc:
            serve(calc, sys.stdin, sys.stdout)
    except (AgentError, OSError) as exc:
        print(str(exc), file=sys.stderr)
        raise SystemExit(1) from exc


if __name__ == "__main__":
    main()
