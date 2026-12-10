"""Import the separate bumper car body and steering wheel at their authored pivots."""
from pathlib import Path
import sys

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_coaster_train import import_ride_mesh

folder = Path(unreal.Paths.project_dir()) / "Saved" / "BumperCockpitFinish"
destination = "/Game/RealScenery/BumperCar"
for name in ("BumperCockpitBody", "BumperSteeringWheel"):
    import_ride_mesh(folder, destination, name)
unreal.log("CHILDLIKE BUMPER COCKPIT ASSETS READY")
