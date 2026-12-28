"""Render four sunlit banks into one RGBA atlas with no runtime volume simulation."""

from pathlib import Path
import subprocess
import tempfile
from PIL import Image

tools = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as d:
    exe = Path(d) / "cumulus"
    subprocess.run(
        ["c++", "-std=c++17", "-O3", "-pthread", tools / "cumulus.cpp", "-o", exe], check=True
    )
    pixels = subprocess.check_output([exe])
    Image.frombytes("RGBA", (1024, 2048), pixels).save(
        tools.parent / "RealisticTextures/T_Cloud_Cumulus.png"
    )
