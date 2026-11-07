"""The UE plugins and the Python client must move together (same protocol version)."""

import json
from pathlib import Path

import twin_common

REPO_ROOT = Path(__file__).resolve().parents[2]


def _plugin_descriptors():
    return sorted(REPO_ROOT.glob("*/*.uplugin"))


def test_all_core_plugins_present():
    names = {path.stem for path in _plugin_descriptors()}
    assert {"TwinSensors", "TwinBridge", "TwinVehicle", "TwinScenario"} <= names


def test_plugin_versions_match_python_client():
    for descriptor in _plugin_descriptors():
        version = json.loads(descriptor.read_text(encoding="utf-8"))["VersionName"]
        assert version == twin_common.__version__, f"{descriptor.name}: {version} != {twin_common.__version__}"
