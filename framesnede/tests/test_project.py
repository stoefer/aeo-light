"""Een project bewaart de naam, de mappen en de lijnen."""

from __future__ import annotations

from pathlib import Path

from framesnede.project import (
    clean_aeo_project,
    default_project_name,
    delete_project,
    list_projects,
    load_project,
    rename_project,
    safe_name,
    save_project_order,
    write_project,
)


def test_default_name_comes_from_the_folder():
    assert default_project_name(r"U:\S16mm\JMD16MM002") == "JMD16MM002"
    assert safe_name("  a/b:c  ") == "a b c"
    assert safe_name("...") == "Project"


def test_project_roundtrip(tmp_path: Path, monkeypatch):
    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    output = tmp_path / "uit"
    output.mkdir()
    saved = {
        "version": 1,
        "name": "JMD16MM002",
        "saved_at": "2026-12-05T18:00:00+00:00",
        "input_dir": str(tmp_path),
        "output_dir": str(output),
        "side": "left",
        "band": 0.36,
        "sensitivity": 50,
        "offsets": {"left": 1, "right": 20, "top": 2, "bottom": 30},
        "sound": False,
        "sound_attached": False,
        "reference_size": None,
        "completed": ["a.png"],
        "done": 1,
        "total": 4,
        "remaining": 3,
    }
    write_project(saved)
    loaded = load_project("JMD16MM002")
    assert loaded["offsets"]["right"] == 20
    assert loaded["remaining"] == 3
    assert (output / "framesnede-project.json").is_file()
    listed = list_projects()
    assert listed[0]["name"] == "JMD16MM002"
    assert listed[0]["done"] == 1


def test_a_project_can_be_renamed_deleted_and_ranked(tmp_path: Path, monkeypatch):
    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    for name in ("Beta", "Alfa"):
        write_project(
            {
                "version": 1,
                "name": name,
                "input_dir": str(tmp_path),
                "output_dir": str(tmp_path / "uit"),
                "offsets": {"left": 1, "right": 20, "top": 2, "bottom": 30},
            }
        )
    assert rename_project("Beta", "Gamma") == "Gamma"
    assert load_project("Gamma")["name"] == "Gamma"
    save_project_order("name", [])
    assert [item["name"] for item in list_projects()] == ["Alfa", "Gamma"]
    save_project_order("custom", ["Gamma", "Alfa"])
    assert [item["name"] for item in list_projects()] == ["Gamma", "Alfa"]
    delete_project("Alfa")
    assert [item["name"] for item in list_projects()] == ["Gamma"]


def test_an_aeo_light_path_is_kept_with_the_project(tmp_path: Path, monkeypatch):
    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    output = tmp_path / "uit"
    output.mkdir()
    path = r"D:\Projecten\Jericho.aeo"
    assert clean_aeo_project(path) == path
    assert clean_aeo_project("regel\nerna") == ""
    saved = {
        "version": 1,
        "name": "Jericho",
        "input_dir": str(tmp_path),
        "output_dir": str(output),
        "aeo_project": path,
        "offsets": {"left": 1, "right": 20, "top": 2, "bottom": 30},
    }
    write_project(saved)
    assert load_project("Jericho")["aeo_project"] == path
