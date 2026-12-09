import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from dualkey_protocol import PIN_MASK, build_frame, crc8, mask_secrets, parse_line  # noqa: E402
import dualkey_logger  # noqa: E402


def test_crc8_known_vectors():
    # CRC-8/SMBUS (poly 0x07, init 0x00) check value
    assert crc8(b"123456789") == 0xF4
    assert crc8(b"") == 0x00
    # The proposal's example frame ($EVT,123456,GRANT,U03,OK*5A) is illustrative;
    # the real CRC of that body is 05.
    assert crc8("EVT,123456,GRANT,U03,OK") == 0x05


def test_build_frame():
    assert build_frame("CMD,LIST") == f"$CMD,LIST*{crc8('CMD,LIST'):02X}\r\n"
    assert build_frame("$CMD,LIST*00") == build_frame("CMD,LIST")


def test_parse_valid_evt():
    fr = parse_line("$EVT,123456,GRANT,U03,OK*05\r\n")
    assert fr.kind == "EVT" and fr.crc_ok and not fr.error
    assert fr.t_ms == 123456 and fr.evt("code") == "GRANT" and fr.evt("id") == "U03"
    assert parse_line("$EVT,123456,GRANT,U03,OK*05").crc_ok  # lower/upper both fine
    assert parse_line("$evt,1,a,b,c*" + f"{crc8('evt,1,a,b,c'):02x}").crc_ok


def test_parse_bad():
    assert parse_line("$EVT,123456,GRANT,U03,OK*5A").crc_ok is False
    assert parse_line("$EVT,123456,GRANT").kind == "BAD"
    assert parse_line("boot banner").kind == "TEXT"
    fr = parse_line(build_frame("EVT,1,GRANT,U03").strip())
    assert fr.crc_ok and "fields" in fr.error


def test_pin_like():
    assert parse_line(build_frame("EVT,1234,GRANT,U03,OK")).pin_like_fields() == []
    assert parse_line(build_frame("EVT,5,DENY,4321,BAD")).pin_like_fields() == ["4321"]


def test_test_id():
    assert dualkey_logger.normalise_test_id("t11") == "T-11"
    assert dualkey_logger.normalise_test_id("T-1") == "T-1"
    import argparse, pytest
    with pytest.raises(argparse.ArgumentTypeError):
        dualkey_logger.normalise_test_id("T-23")


def test_loop_port_end_to_end(tmp_path):
    """pyserial loop:// echoes what we send, so --send exercises tx+rx."""
    rc = dualkey_logger.main(["-p", "loop://", "-t", "T-10", "-o", str(tmp_path),
                              "--send", "CMD,LIST", "-d", "0.5", "-q"])
    run = next(tmp_path.iterdir())
    assert run.name.endswith("_T-10")
    rows = (run / "frames.csv").read_text().splitlines()
    assert len(rows) == 3  # header + tx + echoed rx
    s = json.loads((run / "summary.json").read_text())
    assert s["crc_ok"] == 1 and s["crc_bad"] == 0 and rc == 0


def test_replay_stats(tmp_path):
    cap = tmp_path / "cap.txt"
    cap.write_text("\n".join([
        "DualKey fw v0.1 boot",
        build_frame("EVT,100,GRANT,U03,OK").strip(),
        build_frame("EVT,200,DENY,UID:9A3F,UNKNOWN_CARD").strip(),
        "$EVT,300,GRANT,U03,OK*00",
        build_frame("EVT,50,BOOT,-,OK").strip(),
        build_frame("EVT,60,DENY,1234,BAD").strip(),
    ]) + "\n")
    out = tmp_path / "logs"
    rc = dualkey_logger.main(["--replay", str(cap), "-t", "T-11", "-o", str(out), "-q"])
    s = json.loads((next(out.iterdir()) / "summary.json").read_text())
    assert rc == 1
    assert s["evt_valid"] == 4 and s["crc_bad"] == 1
    assert s["evt_codes"] == {"GRANT": 1, "DENY": 2, "BOOT": 1}
    assert len(s["mcu_resets"]) == 1 and len(s["pin_like_fields"]) == 1

    # replaying our own raw.log keeps the original timestamps
    raw = next(out.iterdir()) / "raw.log"
    out2 = tmp_path / "logs2"
    dualkey_logger.main(["--replay", str(raw), "-o", str(out2), "-q"])
    s2 = json.loads((next(out2.iterdir()) / "summary.json").read_text())
    assert s2["evt_valid"] == 4 and s2["rx_lines"] == 6


def test_mask_secrets_unit():
    fr = mask_secrets(parse_line(build_frame("CMD,ADD,04A1B2C3,1234")))
    assert "1234" not in fr.raw and fr.fields == ["ADD", "04A1B2C3", PIN_MASK]
    assert fr.crc_ok  # CRC still describes the frame that was on the wire
    bad = mask_secrets(parse_line("$CMD,ADD,04A1B2C3,9876"))  # no CRC: still masked
    assert "9876" not in bad.raw and bad.kind == "BAD"
    other = parse_line(build_frame("EVT,1234,GRANT,U03,OK"))
    assert mask_secrets(other) is other  # t_ms may be 4 digits; untouched


def test_add_pin_never_logged(tmp_path):
    """T-21 / NFR-8: an operator-typed PIN must not reach raw.log or frames.csv."""
    pin = "7351"
    rc = dualkey_logger.main(["-p", "loop://", "-t", "T-10", "-o", str(tmp_path),
                              "--send", f"CMD,ADD,04A1B2C3,{pin}", "-d", "0.5", "-q"])
    run = next(tmp_path.iterdir())
    for name in ("raw.log", "frames.csv", "summary.txt", "summary.json"):
        assert pin not in (run / name).read_text(), name
    assert "CMD,ADD,04A1B2C3,****" in (run / "raw.log").read_text()
    s = json.loads((run / "summary.json").read_text())
    assert s["crc_ok"] == 1 and s["crc_bad"] == 0 and rc == 0  # echoed rx frame still valid
    assert s["pin_like_fields"] == []
