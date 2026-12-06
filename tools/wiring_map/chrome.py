"""Headless Google Chrome, shared by screenshots.py and print_sheet.py.

Set CHROME to use a browser somewhere other than the macOS default.
"""

import os
import subprocess

CHROME = os.environ.get("CHROME", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")


def headless(url, *flags):
    """Loads url with the given flags and waits for fonts before it renders."""
    subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--virtual-time-budget=4000", *flags, url],
                   check=True, capture_output=True)
