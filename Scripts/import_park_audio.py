"""Import the park Foley WAVs as Unreal SoundWaves."""
import os
from pathlib import Path

import unreal


def main():
    folder = Path(unreal.Paths.project_dir()) / "Saved" / "ParkAudio"
    destination = "/Game/Audio/Park"
    requested = set(os.environ.get("CHILDLIKE_PARK_AUDIO_NAMES", "").split())
    sounds = sorted(folder.glob("Park*.wav"))
    if requested:
        sounds = [sound for sound in sounds if sound.stem in requested]
        missing = requested.difference(sound.stem for sound in sounds)
        if missing:
            raise RuntimeError(f"Missing park audio WAVs: {', '.join(sorted(missing))}")
    tasks = []
    for sound in sounds:
        task = unreal.AssetImportTask()
        task.filename = str(sound)
        task.destination_path = destination
        task.destination_name = sound.stem
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)
    if not tasks:
        raise RuntimeError("Generate park sound effects in Saved/ParkAudio before importing.")
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for task in tasks:
        clip = unreal.EditorAssetLibrary.load_asset(f"{destination}/{task.destination_name}")
        if not isinstance(clip, unreal.SoundWave):
            raise RuntimeError(f"Could not import {task.filename}.")
        looping = clip.get_name().endswith("Loop")
        clip.set_editor_property("looping", looping)
        if looping:
            clip.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
        if not unreal.EditorAssetLibrary.save_loaded_asset(clip):
            raise RuntimeError(f"Could not save {clip.get_name()}.")
        unreal.log(f"CHILDLIKE PARK SOUND {clip.get_name()} duration={clip.get_editor_property('duration')} looping={looping}")


if __name__ == "__main__":
    main()
