"""Run from an isolated Windows x64 build with data and DLLs. Pass Wine as argv[1] on Linux."""

import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile


def main():
    source = pathlib.Path.cwd()
    with tempfile.TemporaryDirectory(dir=source.parent) as temp:
        root = pathlib.Path(temp)
        for file in [source / "eroclient.exe", *source.glob("*.dll")]:
            shutil.copyfile(file, root / file.name)
        if sys.platform == "win32":
            shutil.copytree(source / "data", root / "data")
        else:
            (root / "data").symlink_to(source / "data", target_is_directory=True)
        (root / "storage.cfg").write_text("add_path $CURRENTDIR\nadd_path data\n")
        config = "gfx_backend OpenGL; gfx_fullscreen 0; gfx_screen_width 1024; gfx_screen_height 768; gfx_refresh_rate 30; snd_enable 0; cl_save_settings 0; cl_show_welcome 0; benchmark_quit 3 frames.txt"

        def run():
            frames = root / "frames.txt"
            if frames.exists():
                frames.unlink()
            subprocess.run([*sys.argv[1:], str(root / "eroclient.exe"), config], cwd=root, check=True, timeout=90)
            assert frames.stat().st_size > 0

        friends = struct.pack("<10I", 200, 0, 0, 1, 0, 0, 1, 1, 0, 0) + bytes(4196 * 104)
        values = [40, 1, 0, 0, 1, 0, 1, 1, 30, 30, 30, 0, 1, 0, 98, 14, 100, 90, 2, 43, 100, 87, 1, 1, 6, 0, 0, 0, 127, 25, 0, 0, 0]
        profile = struct.pack("<Ii64s33i", 11201, 1, b"Audit", *values) + bytes(196 * 15)
        files = {
            "ero_friends_2.bin": friends,
            "ero_profiles_112.bin": profile,
            "ero_backup_112.bin": profile,
            "ero_visual_112.bin": profile,
            "ero_sessions_v1.dat": struct.pack("<ii", 0, 1),
        }
        for name, data in files.items():
            (root / (name + ".tmp")).write_bytes(data)
        run()
        for name, data in files.items():
            assert (root / name).read_bytes() == data, name
            assert not (root / (name + ".tmp")).exists()
            (root / name).rename(root / (name + ".tmp"))
        invalid = dict(files)
        invalid["ero_friends_2.bin"] = struct.pack("<I", 999) + friends[4:]
        invalid["ero_profiles_112.bin"] = profile[:72] + struct.pack("<i", -1) + profile[76:]
        invalid["ero_backup_112.bin"] = profile[:-1]
        invalid["ero_visual_112.bin"] = profile[:8] + bytes([255]) + profile[9:]
        invalid["ero_sessions_v1.dat"] += b"trailing"
        for name, data in invalid.items():
            (root / (name + ".tmp")).write_bytes(data)
        run()
        for name, data in invalid.items():
            assert not (root / name).exists(), name
            if name == "ero_sessions_v1.dat":
                assert (root / (name + ".bad-0")).read_bytes() == data
                (root / name).write_bytes(data)
            else:
                (root / (name + ".tmp")).rename(root / name)
            (root / (name + ".tmp")).write_bytes(files[name])
        run()
        for name, data in invalid.items():
            if name == "ero_sessions_v1.dat":
                assert (root / name).read_bytes() == files[name]
                for slot in range(2):
                    assert (root / f"{name}.bad-{slot}").read_bytes() == data
            else:
                assert (root / name).read_bytes() == data, name
        print("PASS: orphan recovery, invalid snapshots and primary preservation")


if __name__ == "__main__":
    main()
