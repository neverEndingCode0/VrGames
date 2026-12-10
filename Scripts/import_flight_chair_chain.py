"""Import the full-length flight chair chain with its midpoint origin."""
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_coaster_train import import_ride_mesh

folder = Path(unreal.Paths.project_dir()) / "Saved" / "FlightChairChain"
import_ride_mesh(folder, "/Game/RealScenery/ParkFittings", "FlightChairChain")
