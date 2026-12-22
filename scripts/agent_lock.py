#!/usr/bin/env python3
"""Coordinate exclusive file ownership across linked SmartSafe worktrees."""

import argparse
from datetime import datetime, timezone
import fcntl
import json
import os
from pathlib import Path, PurePosixPath
import subprocess
import sys
import tempfile


def git_path(*args):
    result = subprocess.run(
        ["git", "rev-parse", "--path-format=absolute", *args],
        check=True, capture_output=True, text=True,
    )
    return Path(result.stdout.strip()).resolve()


def file_key(root, raw):
    path = PurePosixPath(raw)
    if path.is_absolute() or not path.parts or ".." in path.parts or path.parts[0] == ".git":
        raise ValueError(f"Repo köküne göre dosya yolu gerekli: {raw}")
    candidate = root / path
    resolved = candidate.resolve()
    if candidate != resolved or not resolved.is_relative_to(root) or candidate.is_dir():
        raise ValueError(f"Dosya yolu normal bir repo dosyasına işaret etmeli: {raw}")
    return path.as_posix()


def save_registry(state_path, state):
    with tempfile.NamedTemporaryFile(mode="w", dir=state_path.parent, delete=False) as temp:
        temp_path = Path(temp.name)
        try:
            json.dump(state, temp, ensure_ascii=False, indent=2, sort_keys=True)
            temp.write("\n")
            temp.flush()
            os.fsync(temp.fileno())
            os.replace(temp_path, state_path)
        finally:
            temp_path.unlink(missing_ok=True)


def same_owner(record, owner):
    return record is not None and all(record.get(field) == value for field, value in owner.items())


def execute(args):
    root = git_path("--show-toplevel")
    registry_dir = git_path("--git-common-dir") / "smartsafe-coordination"
    registry_dir.mkdir(mode=0o700, exist_ok=True)
    state_path = registry_dir / "locks.json"

    with (registry_dir / "registry.lock").open("a") as guard:
        fcntl.flock(guard, fcntl.LOCK_EX)
        if state_path.exists():
            state = json.loads(state_path.read_text())
            if not isinstance(state, dict) or any(not isinstance(item, dict) for item in state.values()):
                raise ValueError("Kilit kaydı geçersiz. Kayıt üzerine yazılmadı.")
        else:
            state = {}

        if args.action == "list":
            print(json.dumps(state, ensure_ascii=False, indent=2, sort_keys=True))
            return 0

        keys = list(dict.fromkeys(file_key(root, raw) for raw in args.files))
        owner = {field: getattr(args, field) for field in ("agent", "task", "revision")}
        if any(not value.strip() for value in owner.values()):
            raise ValueError("Ajan, görev ve revizyon boş bırakılamaz.")
        for key in keys:
            record = state.get(key)
            if args.action == "acquire" and record is None:
                continue
            if not same_owner(record, owner):
                detail = (
                    f'{record["agent"]} / {record["task"]} / rev {record["revision"]}'
                    if record else "kilit yok"
                )
                print(f"{key} — {detail}. İşlem uygulanmadı.", file=sys.stderr)
                return 1

        if args.action == "acquire":
            since = datetime.now(timezone.utc).isoformat(timespec="seconds")
            for key in keys:
                state.setdefault(key, {**owner, "acquired_at": since})
            save_registry(state_path, state)
        elif args.action == "release":
            for key in keys:
                del state[key]
            save_registry(state_path, state)

        print(f"{args.action}: {len(keys)} dosya")
        return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("list")
    for action in ("acquire", "check", "release"):
        command = commands.add_parser(action)
        for field in ("agent", "task", "revision"):
            command.add_argument(f"--{field}", required=True)
        command.add_argument("files", nargs="+")
    try:
        return execute(parser.parse_args())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"Kilit aracı hatası: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
