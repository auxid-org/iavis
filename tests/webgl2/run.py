#!/usr/bin/env python3
"""Opens the test page in Chrome without a window, and fails if a test did. CHROME can name another browser of its kind."""
import html
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

NAMES = ["google-chrome", "google-chrome-stable", "chromium", "chromium-browser", "chrome",
         "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"]
chrome = os.environ.get("CHROME") or next((found for name in NAMES if (found := shutil.which(name))), None)
if not chrome:
    sys.exit("no Chrome found. Set CHROME to its path")

page = pathlib.Path(sys.argv[1]).resolve().as_uri()
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
    # SwiftShader draws without a GPU, so the result is the same on every computer.
    done = subprocess.run([chrome, "--headless=new", "--no-sandbox", "--no-first-run", f"--user-data-dir={profile}",
                           "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--virtual-time-budget=20000",
                           "--dump-dom", page], capture_output=True, text=True, timeout=120)
result = re.search(r'<pre id="result">(.*?)</pre>', done.stdout, re.S)
if not result:
    sys.exit("the page gave no result\n" + done.stdout[-2000:] + done.stderr[-4000:])
text = html.unescape(result.group(1))
print(text)
sys.exit(0 if text.rstrip().endswith("exit code 0") else 1)
