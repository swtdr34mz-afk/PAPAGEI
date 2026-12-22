#!/usr/bin/env python3
"""res/toggle.png from toggle.c (run it from the repo's root: python3 tools/toggle/make.py)"""
import os, subprocess, tempfile
from PIL import Image
here = os.path.dirname(os.path.abspath(__file__)); t = tempfile.mkdtemp()
subprocess.check_call(["cc", "-O3", "-ffast-math", "-march=native", f"{here}/toggle.c", "-o", f"{t}/toggle", "-lm"])
subprocess.check_call([f"{t}/toggle", f"{t}/t.raw"])
Image.frombytes("RGBA", (832, 832), open(f"{t}/t.raw", "rb").read()).save(f"{here}/../../res/toggle.png")
