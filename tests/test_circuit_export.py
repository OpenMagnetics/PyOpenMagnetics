"""
Circuit-simulator export: the simulator is chosen by name, and PLECS is reachable from Python.

Before this, export_magnetic_as_subcircuit was hard-wired to NgSpice, so MKF's PLECS exporter
(contributed in MKF #57) could not be used from PyOpenMagnetics at all.
"""
import pytest
import PyOpenMagnetics as pom


@pytest.fixture(scope="module")
def wound_inductor():
    core = pom.calculate_core_data({
        "functionalDescription": {
            "type": "two-piece set",
            "material": "3C95",
            "shape": "E 42/21/15",
            "gapping": [{"type": "subtractive", "length": 0.0005}],
            "numberStacks": 1,
        }
    }, True)
    bobbin = pom.create_basic_bobbin(core, True)
    coil = pom.wind({
        "bobbin": bobbin,
        "functionalDescription": [{
            "name": "Primary",
            "numberTurns": 20,
            "numberParallels": 1,
            "isolationSide": "primary",
            "wire": pom.find_wire_by_name("Round 0.5 - Grade 1"),
        }],
    }, 1, [1.0], [0], [[0.001, 0.001]])
    return {"core": core, "coil": coil}


def test_default_stays_a_spice_subcircuit(wound_inductor):
    assert ".subckt" in pom.export_magnetic_as_subcircuit(wound_inductor).lower()


def test_plecs_subcircuit(wound_inductor):
    plecs = pom.export_magnetic_as_subcircuit(wound_inductor, simulator="PLECS",
                                              frequency=100e3, temperature=25)
    assert plecs.startswith("Plecs {")
    assert ".subckt" not in plecs.lower()


def test_plecs_symbol(wound_inductor, inductor_inputs):
    result = pom.export_magnetic_as_symbol(wound_inductor, inductor_inputs, simulator="PLECS")
    assert len(result["data"]) > 0


def test_unknown_simulator_raises_and_names_the_valid_ones(wound_inductor):
    with pytest.raises(Exception) as error:
        pom.export_magnetic_as_subcircuit(wound_inductor, simulator="Plecs")
    assert "PLECS" in str(error.value) and "NgSpice" in str(error.value)
