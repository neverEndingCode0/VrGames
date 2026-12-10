"""Import the open-deck pirate ship and restraint with separate origins."""
import sys
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_coaster_train import import_ride_mesh


folder = Path(unreal.Paths.project_dir()) / "Saved" / "PirateDeck"
for name in ("PirateGondola", "PirateLapBar"):
    import_ride_mesh(folder, "/Game/RealScenery/PirateShip", name)
