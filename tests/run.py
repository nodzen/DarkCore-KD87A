"""Run with the freshly linked APROM. No path to real hardware."""

from board import Board, folder
import service
import gaming
import handoff
import rgb_save
import storage

if __name__ == "__main__":
    if not __debug__:
        raise SystemExit("Enable assertions to run the test suite")
    Board(127, pdid=0, identity=None)
    service.exercise(Board, folder)
    storage.validate(Board)
    gaming.validate(Board)
    handoff.run(Board)
    rgb_save.run(Board)
    rgb_save.verify_protection(Board)
