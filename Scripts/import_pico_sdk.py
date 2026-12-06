"""Import just the PICO OpenXR plugin required by the UE 5.8 project."""
import json
from pathlib import Path
import shutil
import sys
from zipfile import ZipFile


def enable_mac_shader_cooking(descriptor):
    settings = json.loads(descriptor.read_text(encoding="utf-8-sig"))
    platforms = settings.get("SupportedTargetPlatforms")
    # The SDK's Mac modules must load in the cook commandlet to register PICO global shaders.
    if platforms and "Mac" not in platforms:
        platforms.append("Mac")
        descriptor.write_text(json.dumps(settings, indent="\t") + "\n", encoding="utf-8")


def main():
    root = Path(__file__).resolve().parents[1]
    archive = Path(sys.argv[1]) if len(sys.argv) == 2 else root / "downloads/PICO-Unreal-SDK-6.2.1-20261111.zip"
    plugin = root / "Plugins/PICOOpenXR"
    descriptor = plugin / "PICOOpenXR.uplugin"
    if descriptor.is_file():
        enable_mac_shader_cooking(descriptor)
        print(f"PICO OpenXR already present at {plugin}")
        return
    with ZipFile(archive) as sdk:
        suffix = "UE_5.8/Plugins/PICOOpenXR/PICOOpenXR.uplugin"
        descriptors = [name for name in sdk.namelist() if name == suffix or name.endswith('/' + suffix)]
        if len(descriptors) != 1:
            raise RuntimeError("Expected exactly one UE 5.8 PICOOpenXR plugin in the archive")
        prefix = descriptors[0].removesuffix("Plugins/PICOOpenXR/PICOOpenXR.uplugin")
        items = []
        for entry in sdk.infolist():
            if entry.is_dir() or not entry.filename.startswith(prefix + "Plugins/PICOOpenXR/"):
                continue
            path = Path(entry.filename.removeprefix(prefix))
            if ".." in path.parts or any(part in ("Binaries", "Intermediate") for part in path.parts):
                continue
            items.append((entry, root / path))
        if not any(path.name == "PICOOpenXR.uplugin" for _, path in items):
            raise RuntimeError("This archive does not contain the UE 5.8 PICOOpenXR plugin")
        items.sort(key=lambda item: item[1].name == "PICOOpenXR.uplugin")
        for entry, output in items:
            output.parent.mkdir(parents=True, exist_ok=True)
            with sdk.open(entry) as source, output.open("wb") as target:
                shutil.copyfileobj(source, target)
    enable_mac_shader_cooking(descriptor)
    print(f"Imported PICO OpenXR to {plugin}")


if __name__ == "__main__":
    main()
