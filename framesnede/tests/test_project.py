"""Een project bewaart de naam, de mappen en de lijnen."""

from __future__ import annotations

from pathlib import Path

from framesnede.project import (
    clean_aeo_project,
    clean_aeo_settings,
    create_project,
    default_project_name,
    delete_project,
    list_projects,
    load_project,
    projects_dir,
    rename_project,
    safe_name,
    save_project_order,
    set_projects_dir,
    write_project,
)
from framesnede.server import _save_project


def test_projects_folder_can_be_changed(tmp_path: Path, monkeypatch):
    first = tmp_path / "eerste"
    second = tmp_path / "tweede"
    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(first))
    assert projects_dir() == first
    assert set_projects_dir(str(second)) == second
    created = create_project("Nieuwe film")
    assert created["name"] == "Nieuwe film"
    assert (second / "Nieuwe film.json").is_file()
    assert not (first / "Nieuwe film.json").exists()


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
    folder = tmp_path / "projecten"
    (folder / "Gamma.aeo").write_text("AEO-Light Project Settings\n", encoding="utf-8")
    assert rename_project("Gamma", "Delta") == "Delta"
    assert (folder / "Delta.aeo").is_file()
    assert not (folder / "Gamma.aeo").exists()
    delete_project("Delta")
    assert not (folder / "Delta.aeo").exists()


def test_a_new_project_keeps_later_actions(tmp_path: Path, monkeypatch):
    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    created = create_project("Filmrol")
    assert created["name"] == "Filmrol"
    assert load_project("Filmrol")["input_dir"] == ""
    source = tmp_path / "bron"
    source.mkdir()
    saved = _save_project(
        {
            "partial": True,
            "name": "Filmrol",
            "input_dir": str(source),
            "output_dir": str(tmp_path / "uit"),
            "side": "left",
            "offsets": {"left": 4, "right": 40, "top": 6, "bottom": 50},
            "band": 0.3,
            "sensitivity": 40,
        }
    )
    assert saved["name"] == "Filmrol"
    loaded = load_project("Filmrol")
    assert loaded["input_dir"] == str(source.resolve())
    assert loaded["offsets"]["right"] == 40
    settings = "AEO-Light Project Settings\nLift = 7\n"
    _save_project({"partial": True, "name": "Filmrol", "aeo_settings": settings})
    kept = _save_project({"partial": True, "name": "Filmrol", "input_dir": str(source)})
    assert kept["name"] == "Filmrol"
    assert load_project("Filmrol")["offsets"]["right"] == 40
    assert load_project("Filmrol")["aeo_settings"] == settings
    try:
        create_project("Filmrol")
    except ValueError as error:
        assert "bestaat al" in str(error)
    else:
        raise AssertionError("een bestaande naam moet geweigerd worden")


def test_an_aeo_light_path_is_kept_with_the_project(tmp_path: Path, monkeypatch):
    monkeypatch.setenv("FRAMESNEDE_PROJECTS", str(tmp_path / "projecten"))
    output = tmp_path / "uit"
    output.mkdir()
    path = r"D:\Projecten\Jericho.aeo"
    assert clean_aeo_project(path) == path
    assert clean_aeo_project("regel\nerna") == ""
    settings = "AEO-Light Project Settings\nLift = 4\n"
    assert clean_aeo_settings(settings) == settings
    assert clean_aeo_settings("geen project") == ""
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
