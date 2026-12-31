#!/usr/bin/env python3
"""Deletes old completed GitHub Actions runs so the workflow history stays bounded.

Every workflow keeps its KEEP newest completed runs; queued and in-progress runs are never
touched. Runs are deleted through the REST API and rate limits are waited out. The workflow
workflow-runs-cleanup.yml runs this script every day; it can also be dispatched by hand with
dry_run to see what would be removed.
"""

from __future__ import annotations

import json
import os
import sys
import time
import urllib.error
import urllib.request
from collections import defaultdict
from pathlib import Path

API_URL = os.environ.get("GITHUB_API_URL", "https://api.github.com").rstrip("/")
REPOSITORY = os.environ.get("GITHUB_REPOSITORY", "")
TOKEN = os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN") or ""
KEEP = max(0, int(os.environ.get("KEEP", "30")))
MAX_DELETE = max(0, int(os.environ.get("MAX_DELETE", "2000")))
DRY_RUN = os.environ.get("DRY_RUN", "").strip().lower() in {"1", "true", "yes"}
USER_AGENT = "emulationstation-re-workflow-runs-cleanup"


def api(method: str, path: str) -> tuple[int, bytes]:
    """Calls the GitHub REST API, waiting when a rate limit is reached."""
    url = f"{API_URL}{path}"
    headers = {
        "Accept": "application/vnd.github+json",
        "Authorization": f"Bearer {TOKEN}",
        "User-Agent": USER_AGENT,
        "X-GitHub-Api-Version": "2022-11-28",
    }
    for attempt in range(6):
        request = urllib.request.Request(url, method=method, headers=headers)
        try:
            with urllib.request.urlopen(request, timeout=60) as response:
                return response.status, response.read()
        except urllib.error.HTTPError as error:
            body = error.read()
            if method == "DELETE" and error.code == 404:
                return error.code, body
            message = body.decode("utf-8", "replace").lower()
            retry_after = error.headers.get("Retry-After")
            rate_limited = (
                error.code == 429 or error.headers.get("X-RateLimit-Remaining") == "0" or "rate limit" in message
            )
            if rate_limited and attempt < 5:
                wait = min(60 * (2**attempt), 300)
                if retry_after and retry_after.isdigit():
                    wait = int(retry_after)
                print(
                    f"GitHub API rate limit ({method} {path}), waiting {wait}s",
                    flush=True,
                )
                time.sleep(wait)
                continue
            raise RuntimeError(f"GitHub API {method} {path} failed: HTTP {error.code}: {body[:300]!r}") from error
    raise RuntimeError(f"GitHub API {method} {path} kept being rate limited")


def list_runs() -> list[dict]:
    """All workflow runs of the repository, newest first as the API gives them."""
    runs: list[dict] = []
    page = 1
    while True:
        _, body = api(
            "GET",
            f"/repos/{REPOSITORY}/actions/runs?per_page=100&page={page}",
        )
        data = json.loads(body)
        batch = data.get("workflow_runs", [])
        runs.extend(batch)
        total = int(data.get("total_count", len(runs)))
        if not batch or len(runs) >= total:
            break
        page += 1
    return runs


def runs_to_delete(runs: list[dict]) -> tuple[list[dict], int, int]:
    """Completed runs past the newest KEEP of each workflow."""
    groups: dict[object, list[dict]] = defaultdict(list)
    for run in runs:
        key = run.get("workflow_id") or run.get("path") or run.get("name")
        groups[key].append(run)

    old: list[dict] = []
    active = 0
    for group in groups.values():
        group.sort(
            key=lambda run: (run.get("created_at", ""), run.get("id", 0)),
            reverse=True,
        )
        completed = [run for run in group if run.get("status") == "completed"]
        active += len(group) - len(completed)
        old.extend(completed[KEEP:])
    old.sort(key=lambda run: (run.get("created_at", ""), run.get("id", 0)))
    return old, len(groups), active


def write_summary(lines: list[str]) -> None:
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with Path(summary).open("a", encoding="utf-8") as file:
            file.write("\n".join(lines) + "\n")


def main() -> int:
    if not REPOSITORY or not TOKEN:
        print("GITHUB_REPOSITORY and GH_TOKEN/GITHUB_TOKEN are required", file=sys.stderr)
        return 2

    runs = list_runs()
    old, workflow_count, active = runs_to_delete(runs)
    doomed = old[:MAX_DELETE]
    print(
        f"{len(runs)} runs, {workflow_count} workflows, {active} active; "
        f"{len(old)} completed runs beyond the newest {KEEP} per workflow, "
        f"{len(doomed)} to remove" + (" (dry run)" if DRY_RUN else ""),
        flush=True,
    )

    deleted = 0
    missing = 0
    failed = 0
    for index, run in enumerate(doomed, 1):
        if DRY_RUN:
            deleted += 1
            continue
        try:
            status, _ = api(
                "DELETE",
                f"/repos/{REPOSITORY}/actions/runs/{run['id']}",
            )
        except RuntimeError as error:
            failed += 1
            print(f"Failed to delete run {run['id']}: {error}", flush=True)
            continue
        if status == 404:
            missing += 1
        else:
            deleted += 1
        if index % 100 == 0:
            print(f"Processed {index}/{len(doomed)} runs", flush=True)

    action = "Would delete" if DRY_RUN else "Deleted"
    remaining = len(old) - len(doomed)
    lines = [
        "### Workflow runs cleanup",
        "",
        f"- {len(runs)} runs in {workflow_count} workflows ({active} active, kept)",
        f"- {action} {deleted} completed runs older than the newest {KEEP} per workflow",
    ]
    if missing:
        lines.append(f"- {missing} runs were already gone")
    if failed:
        lines.append(f"- {failed} deletions failed")
    if remaining > 0:
        lines.append(f"- {remaining} more old runs are left for the next run (limit {MAX_DELETE} per invocation)")
    print("\n".join(lines), flush=True)
    write_summary(lines)
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
