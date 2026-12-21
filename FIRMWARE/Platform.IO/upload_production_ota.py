"""Build and upload Smart Safe production firmware over the local network."""

import argparse
import getpass
import ipaddress
import json
from pathlib import Path
import runpy
import shutil
import socket
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("device_ip", type=ipaddress.IPv4Address,
                        help="ESP32-CAM IPv4 address reported by the Smart Safe dashboard")
    parser.add_argument("--gui-password", action="store_true",
                        help="Prompt privately with Zenity instead of in the terminal")
    options = parser.parse_args()
    if not options.device_ip.is_private or options.device_ip.is_loopback:
        parser.error("Use the device's private LAN address.")
    if not options.gui_password and not sys.stdin.isatty():
        parser.error("Run in a terminal or use --gui-password.")

    pio = shutil.which("pio") or shutil.which("platformio")
    if not pio:
        local_pio = Path.home() / ".local" / "bin" / "pio"
        if local_pio.is_file():
            pio = str(local_pio)
        else:
            parser.error("PlatformIO Core is not installed or is missing from PATH.")

    project = Path(__file__).resolve().parent
    profile = "esp32cam-production"
    subprocess.run([pio, "run", "--project-dir", str(project), "--environment", profile], check=True)
    info = json.loads(subprocess.check_output([pio, "system", "info", "--json-output"], text=True))
    core_info = info["core_dir"]
    core_dir = core_info["value"] if isinstance(core_info, dict) else core_info
    uploader = Path(core_dir) / "packages/framework-arduinoespressif32/tools/espota.py"
    image = project / ".pio" / "build" / profile / "firmware.bin"

    device_ip = str(options.device_ip)
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as route:
        route.connect((device_ip, 3232))
        host_ip = route.getsockname()[0]

    if options.gui_password:
        dialog = subprocess.run(
            ["zenity", "--password", "--title", "Smart Safe production OTA"],
            stdout=subprocess.PIPE, text=True, check=False,
        )
        if dialog.returncode:
            return 1
        password = dialog.stdout.removesuffix("\n")
    else:
        password = getpass.getpass("Smart Safe OTA password: ")
    if not password:
        parser.error("An OTA password is required.")

    # Call the installed uploader in-process so its password stays out of OS command arguments.
    espota = runpy.run_path(str(uploader))["main"]
    return espota(["--ip", device_ip, "--host_ip", host_ip, "--port", "3232",
                   "--progress", "--file", str(image), "--auth", password])


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, subprocess.CalledProcessError) as error:
        sys.exit(f"OTA upload failed: {error}")
