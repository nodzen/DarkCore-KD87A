"""Extract only the exact KD87A DP 1.04.01 rollback image. Never run the updater."""

import argparse
from hashlib import sha256
from pathlib import Path

UPDATER = "61cbef9168cb68865a178024ab77372a69eafe665f415ac35e204f530571f08b"
DP = "c9942fdffdeb5efe85748b8098b9d1632c7f6986d17f73795014b4ac31133cac"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("updater", type=Path, help="GK8110DPRGB_V10401.exe")
    args = parser.parse_args()
    with args.updater.open("rb") as source:
        if sha256(source.read()).hexdigest() != UPDATER:
            parser.error("Not the supported DP updater")
        source.seek(0x2CDE08)
        data = source.read(65536)
    if len(data) != 65536 or sha256(data).hexdigest() != DP:
        parser.error("Unexpected firmware data")
    try:
        with Path("DP.bin").open("xb") as out:
            out.write(data)
    except FileExistsError:
        parser.error("DP.bin already exists; not overwritten")
    print(f"{DP}  DP.bin")


if __name__ == "__main__":
    main()
