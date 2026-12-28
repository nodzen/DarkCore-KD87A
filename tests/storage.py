"""Exercise both profile banks, including interrupted writes and cold restart."""


def validate(Board):
    def boot(saved=None):
        b = Board(127, saved)
        b.start()
        b.frame()
        return b

    def pages(b):
        return bytes(b.u.mem_read(0x9C00, 1024))

    board = boot()
    first = board.cmd(1)
    assert board.generation == 0 and len(first) == 12
    for generation in (1, 2):
        assert board.cmd(3) == first and board.generation == generation
        good = pages(board)
        board.ops.clear()
        assert board.cmd(3) == first and not board.ops and pages(board) == good
        next_profile = bytes([3 - first[0]]) + first[1:]
        for failure in range(1, 114):
            b = boot(good)
            assert b.cmd(2, next_profile) == next_profile
            b.fail = failure
            b.cmd(3, error=1)
            assert len(b.ops) == failure
            cold = boot(pages(b))
            assert cold.cmd(1) == first and cold.generation == generation
        assert board.cmd(2, next_profile) == next_profile
        first = next_profile
    assert board.cmd(3) == first and board.generation == 3
    damaged = bytearray(pages(board))
    damaged[15] ^= 1
    cold = boot(bytes(damaged))
    assert cold.cmd(1) != first and cold.generation == 2
    print(
        "PASS profile: 226 interrupted saves across both banks, unchanged SAVE skips erase, CRC fallback"
    )
