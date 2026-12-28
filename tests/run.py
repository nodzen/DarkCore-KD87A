"""Run with the freshly linked APROM. No path to real hardware."""

import effects
import gaming
import handoff
import rgb_save
import service
import storage
from board import Board, folder

if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Enable assertions to run the test suite")
    Board(127, pdid=0, identity=None)
    service.exercise(Board, folder)
    storage.validate(Board)
    storage.save_watchdog(Board)
    effects.run(Board)
    effects.timing(Board)
    effects.spatial(Board)
    effects.stripes(Board)
    effects.usb_lifetime(Board)
    effects.input_priority(Board)
    gaming.socd_profile(Board)
    gaming.validate(Board)
    handoff.run(Board)
    rgb_save.run(Board)
    rgb_save.verify_protection(Board)
