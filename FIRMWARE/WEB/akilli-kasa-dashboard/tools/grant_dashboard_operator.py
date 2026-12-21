#!/usr/bin/env python3
"""Grant operator/admin to a separate dashboard user using an authorized gcloud session.

Defaults to a read-only preview. No service-account key or extra Python package
is needed. Run in Google Cloud Shell, or with gcloud installed and signed in.
"""

import argparse
import json
import shutil
import subprocess
import sys
import urllib.error
import urllib.request

PROJECT = "smartsafe-8f4f9"


def dashboard_claims(user, role="operator"):
    if role not in ("operator", "admin"):
        raise ValueError("Unsupported dashboard role")
    if user.get("disabled"):
        raise ValueError("Account is disabled; no change made")
    claims = json.loads(user.get("customAttributes") or "{}")
    if not isinstance(claims, dict):
        raise ValueError("Invalid existing claims; no change made")
    if "device_id" in claims:
        raise ValueError("Refusing to grant dashboard access to a device account")
    return {**claims, role: True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--uid", required=True)
    parser.add_argument("--role", choices=("operator", "admin"), default="operator")
    parser.add_argument("--apply", action="store_true", help="Apply and verify the requested claim")
    args = parser.parse_args()
    if not args.uid or len(args.uid) > 128:
        parser.error("UID must be 1..128 characters")
    if not shutil.which("gcloud"):
        raise RuntimeError("gcloud is unavailable. Run this file in an authorized Google Cloud Shell")
    token = subprocess.run(
        ["gcloud", "auth", "print-access-token"], check=True, capture_output=True,
        text=True, timeout=30
    ).stdout.strip()
    if not token:
        raise RuntimeError("No Google OAuth access token available")

    def request(action, payload):
        req = urllib.request.Request(
            f"https://identitytoolkit.googleapis.com/v1/projects/{PROJECT}/accounts:{action}",
            data=json.dumps(payload).encode(),
            headers={
                "Authorization": "Bearer " + token,
                "Content-Type": "application/json",
                "x-goog-user-project": PROJECT
            }
        )
        try:
            with urllib.request.urlopen(req, timeout=20) as response:
                return json.load(response)
        except urllib.error.HTTPError as error:
            raise RuntimeError(f"Firebase admin request failed: HTTP {error.code}") from None

    def lookup():
        users = request("lookup", {"localId": [args.uid]}).get("users", [])
        if len(users) != 1 or users[0].get("localId") != args.uid:
            raise RuntimeError("UID not found in the expected project; no change made")
        return users[0]

    user = lookup()
    claims = dashboard_claims(user, args.role)
    print(f"Project: {PROJECT}; UID: {args.uid}; requested role: {args.role}")
    if not args.apply:
        print("PREVIEW ONLY: account verified; no claims changed. Add --apply to grant the role.")
        return
    current = json.loads(user.get("customAttributes") or "{}")
    if current != claims:
        request("update", {"localId": args.uid, "customAttributes": json.dumps(claims)})
    confirmed = json.loads(lookup().get("customAttributes") or "{}")
    if confirmed != claims:
        raise RuntimeError("Claims could not be verified; inspect account before retrying")
    print(f"VERIFIED: {args.role}=true; previous claims preserved. Sign out and sign in on dashboard.")


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, ValueError, subprocess.SubprocessError, urllib.error.URLError) as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
