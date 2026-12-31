#!/usr/bin/env python3
"""Tests that run on a PC, without a board and without an emulator.
    python3 tests/run.py usb             the real programs/usb.h against a model of the USB controller, a hub and keyboards
    python3 tests/run.py lan             the real programs/net-usb.h against the same controller and USB LAN adapters
Each test is a folder here with a check.py. Exit code 0: every case is ok."""
import importlib.util, pathlib, sys

here = pathlib.Path(__file__).resolve().parent
names = sorted(p.parent.name for p in here.glob("*/check.py"))
if len(sys.argv) < 2 or sys.argv[1] not in names:
    sys.exit(f"{__doc__}\nTests: {' '.join(names)}")
spec = importlib.util.spec_from_file_location("check", here / sys.argv[1] / "check.py")
check = importlib.util.module_from_spec(spec)
spec.loader.exec_module(check)
sys.exit(check.main(sys.argv[2:]))
