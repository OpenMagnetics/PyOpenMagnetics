#include "advisers.h"

namespace PyMKF {

namespace {

// A result's reference is only the lookup key for the per-filter scoring breakdown, and BOTH
// manufacturerInfo and its reference are optional in MAS. Six result loops dereferenced both
// unconditionally, so a catalogue entry carrying no reference killed the whole call with an
// anonymous "bad optional access" — at the very end, after every candidate had already been
// advised and scored. (One of the six did not even use the value it dereferenced; that line is
// gone.) An absent reference is not an error, it just means there is no per-filter breakdown to
// attach to that result.
std::optional<std::string> magnetic_reference(const OpenMagnetics::Magnetic& magnetic) {
    if (!magnetic.get_manufacturer_info()) {
        return std::nullopt;
    }
    return magnetic.get_manufacturer_info()->get_reference();
}

} // namespace

json calculate_advised_cores(json inputsJson, json weightsJson, int maximumNumberResults, json coreModeJson) {
    OpenMagnetics::Inputs inputs(inputsJson);
    OpenMagnetics::CoreAdviser::CoreAdviserModes coreMode;
    from_json(coreModeJson, coreMode);
    std::map<std::string, double> weightsKeysJson = weightsJson;
    std::map<OpenMagnetics::CoreAdviser::CoreAdviserFilters, double> weights;

    weights[OpenMagnetics::CoreAdviser::CoreAdviserFilters::COST] = 1;
    weights[OpenMagnetics::CoreAdviser::CoreAdviserFilters::EFFICIENCY] = 1;
    weights[OpenMagnetics::CoreAdviser::CoreAdviserFilters::DIMENSIONS] = 1;

    for (auto const& [filterName, weight] : weightsKeysJson) {
        OpenMagnetics::CoreAdviser::CoreAdviserFilters filter;
        OpenMagnetics::from_json(filterName, filter);
        weights[filter] = weight;
    }

    OpenMagnetics::CoreAdviser coreAdviser;
    coreAdviser.set_mode(coreMode);
    auto masMagnetics = coreAdviser.get_advised_core(inputs, weights, maximumNumberResults);

    auto scoringsPerFilter = coreAdviser.get_scorings();

    json results = json();
    results["data"] = json::array();
    for (auto& [masMagnetic, scoring] : masMagnetics) {
        auto name = magnetic_reference(masMagnetic.get_magnetic());
        json result;
        json masJson;
        to_json(masJson, masMagnetic);
        result["mas"] = masJson;
        result["scoring"] = scoring;
        if (name && scoringsPerFilter.count(*name)) {
            json filterScorings;
            for (auto& [filter, filterScore] : scoringsPerFilter[*name]) {
                filterScorings[std::string(magic_enum::enum_name(filter))] = filterScore;
            }
            result["scoringPerFilter"] = filterScorings;
        }
        results["data"].push_back(result);
    }

    sort(results["data"].begin(), results["data"].end(), [](json& b1, json& b2) {
        return b1["scoring"] > b2["scoring"];
    });

    OpenMagnetics::settings.reset();

    return results;
}

json calculate_advised_magnetics(json inputsJson, int maximumNumberResults, json coreModeJson) {
    OpenMagnetics::Inputs inputs(inputsJson);
    OpenMagnetics::CoreAdviser::CoreAdviserModes coreMode;
    from_json(coreModeJson, coreMode);

    OpenMagnetics::MagneticAdviser magneticAdviser;
    magneticAdviser.set_core_mode(coreMode);
    auto masMagnetics = magneticAdviser.get_advised_magnetic(inputs, maximumNumberResults);

    auto scoringsPerFilter = magneticAdviser.get_scorings();

    json results = json();
    results["data"] = json::array();
    for (auto& [masMagnetic, scoring] : masMagnetics) {
        auto name = magnetic_reference(masMagnetic.get_magnetic());
        json result;
        json masJson;
        to_json(masJson, masMagnetic);
        result["mas"] = masJson;
        result["scoring"] = scoring;
        if (name && scoringsPerFilter.count(*name)) {
            json filterScorings;
            for (auto& [filter, filterScore] : scoringsPerFilter[*name]) {
                filterScorings[std::string(magic_enum::enum_name(filter))] = filterScore;
            }
            result["scoringPerFilter"] = filterScorings;
        }
        results["data"].push_back(result);
    }

    sort(results["data"].begin(), results["data"].end(), [](json& b1, json& b2) {
        return b1["scoring"] > b2["scoring"];
    });

    return results;
}

json calculate_advised_magnetics_with_filters(json inputsJson, json filterFlowJson, int maximumNumberResults, json coreModeJson) {
    // FAST custom design driven by a CALLER-SUPPLIED filter flow: strictlyRequired
    // filters (e.g. DC/EFFECTIVE_CURRENT_DENSITY, which the default custom flow
    // omits) DROP any wound candidate that fails them, so designed windings are
    // current-density gated while the fast path's loss ranking + core search are
    // preserved. Exposes MagneticAdviser::get_advised_magnetic_fast(inputs, flow, n).
    OpenMagnetics::Inputs inputs(inputsJson);
    OpenMagnetics::CoreAdviser::CoreAdviserModes coreMode;
    from_json(coreModeJson, coreMode);

    std::vector<OpenMagnetics::MagneticFilterOperation> filterFlow;
    for (auto filterJson : filterFlowJson) {
        OpenMagnetics::MagneticFilterOperation filter(filterJson);
        filterFlow.push_back(filter);
    }

    OpenMagnetics::MagneticAdviser magneticAdviser;
    magneticAdviser.set_core_mode(coreMode);
    auto masMagnetics = magneticAdviser.get_advised_magnetic_fast(inputs, filterFlow, maximumNumberResults);

    auto scoringsPerFilter = magneticAdviser.get_scorings();

    json results = json();
    results["data"] = json::array();
    for (auto& [masMagnetic, scoring] : masMagnetics) {
        auto name = magnetic_reference(masMagnetic.get_magnetic());
        json result;
        json masJson;
        to_json(masJson, masMagnetic);
        result["mas"] = masJson;
        result["scoring"] = scoring;
        if (name && scoringsPerFilter.count(*name)) {
            json filterScorings;
            for (auto& [filter, filterScore] : scoringsPerFilter[*name]) {
                filterScorings[std::string(magic_enum::enum_name(filter))] = filterScore;
            }
            result["scoringPerFilter"] = filterScorings;
        }
        results["data"].push_back(result);
    }

    sort(results["data"].begin(), results["data"].end(), [](json& b1, json& b2) {
        return b1["scoring"] > b2["scoring"];
    });

    return results;
}

json calculate_advised_magnetics_fast(json inputsJson, int maximumNumberResults, json coreModeJson) {
    OpenMagnetics::Inputs inputs(inputsJson);
    OpenMagnetics::CoreAdviser::CoreAdviserModes coreMode;
    from_json(coreModeJson, coreMode);

    OpenMagnetics::MagneticAdviser magneticAdviser;
    magneticAdviser.set_core_mode(coreMode);
    auto masMagnetics = magneticAdviser.get_advised_magnetic_fast(inputs, maximumNumberResults);

    json results = json();
    results["data"] = json::array();
    for (auto& [masMagnetic, scoring] : masMagnetics) {
        json result;
        json masJson;
        to_json(masJson, masMagnetic);
        result["mas"] = masJson;
        result["scoring"] = scoring;
        results["data"].push_back(result);
    }

    return results;
}

// The candidates the adviser excluded because evaluating them raised (a filter or the final
// simulation threw), each with the error. They are not ranked; this says which and why, instead of
// the result silently holding fewer parts.
static json failed_candidates_to_json(const OpenMagnetics::MagneticAdviser& magneticAdviser) {
    json failedCandidates = json::array();
    for (const auto& [reference, error] : magneticAdviser.get_failed_candidates()) {
        failedCandidates.push_back({{"reference", reference}, {"error", error}});
    }
    return failedCandidates;
}

json calculate_advised_magnetics_from_catalog(json inputsJson, json catalogJson, int maximumNumberResults) {
    OpenMagnetics::settings.set_coil_delimit_and_compact(true);
    OpenMagnetics::Inputs inputs(inputsJson);
    std::map<OpenMagnetics::MagneticFilters, double> weights;

    std::vector <OpenMagnetics::Magnetic> catalog;

    for (auto magneticJson : catalogJson) {
        OpenMagnetics::Magnetic magnetic(magneticJson);
        catalog.push_back(magnetic);
    }

    OpenMagnetics::MagneticAdviser magneticAdviser;
    auto masMagnetics = magneticAdviser.get_advised_magnetic(inputs, catalog, maximumNumberResults);

    auto scoringsPerFilter = magneticAdviser.get_scorings();
    const auto& lossesNotEvaluable = magneticAdviser.get_losses_not_evaluable();
    const auto& judgedFrequencies = magneticAdviser.get_judged_frequencies();
    const auto& measuredFrequencies = magneticAdviser.get_measured_frequencies();

    json results = json();
    results["data"] = json::array();
    for (auto& [masMagnetic, scoring] : masMagnetics) {
        auto name = magnetic_reference(masMagnetic.get_magnetic());
        json result;
        json masJson;
        to_json(masJson, masMagnetic);
        result["mas"] = masJson;
        result["scoring"] = scoring;
        if (name && scoringsPerFilter.count(*name)) {
            json filterScorings;
            for (auto& [filter, filterScore] : scoringsPerFilter[*name]) {
                filterScorings[std::string(magic_enum::enum_name(filter))] = filterScore;
            }
            result["scoringPerFilter"] = filterScorings;
        }
        // A part whose core material has no core-loss model is ranked without the loss filters
        // and returned without simulated outputs; this field says so, and why.
        if (name && lossesNotEvaluable.count(*name)) {
            result["lossesNotEvaluable"] = lossesNotEvaluable.at(*name);
        }
        // The requirement frequencies each frequency-wise filter judged this part on. IMPEDANCE
        // judges a minimumImpedance point inside the core material's tabulated mu(f) range on the
        // model, and outside it on the part's measured common-mode |Z| when the datasheet has one;
        // a point not listed here was not judged (neither passed nor failed).
        if (name && judgedFrequencies.count(*name)) {
            json judged;
            for (auto& [filter, frequencies] : judgedFrequencies.at(*name)) {
                judged[std::string(magic_enum::enum_name(filter))] = frequencies;
            }
            result["judgedFrequencies"] = judged;
        }
        // The subset of judgedFrequencies judged on the part's own measured data instead of the
        // model: IMPEDANCE judges a point outside the material's mu(f) range on the datasheet's
        // measured common-mode |Z| (zero-bias impedancePoints, log-log interpolated, never
        // extrapolated). An empty list: every judged point used the model.
        if (name && measuredFrequencies.count(*name)) {
            json measured;
            for (auto& [filter, frequencies] : measuredFrequencies.at(*name)) {
                measured[std::string(magic_enum::enum_name(filter))] = frequencies;
            }
            result["measuredFrequencies"] = measured;
        }
        results["data"].push_back(result);
    }

    sort(results["data"].begin(), results["data"].end(), [](json& b1, json& b2) {
        return b1["scoring"] > b2["scoring"];
    });
    results["failedCandidates"] = failed_candidates_to_json(magneticAdviser);

    return results;
}

json calculate_advised_magnetics_from_cache(json inputsJson, json filterFlowJson, int maximumNumberResults, std::optional<std::vector<std::string>> references, bool simulateResults) {
    OpenMagnetics::settings.set_coil_delimit_and_compact(true);
    OpenMagnetics::Inputs inputs(inputsJson);

    std::vector<OpenMagnetics::MagneticFilterOperation> filterFlow;
    for (auto filterJson : filterFlowJson) {
        OpenMagnetics::MagneticFilterOperation filter(filterJson);
        filterFlow.push_back(filter);
    }

    if (OpenMagnetics::magneticsCache.size() == 0) {
        throw std::runtime_error("No magnetics found in cache");
    }

    // simulateResults=false returns the ranked parts with their scores and no simulated outputs:
    // a caller that re-ranks many results itself need not pay a full simulation for each.
    OpenMagnetics::MagneticAdviser magneticAdviser(simulateResults);
    // `references` restricts the search to those cached parts -- one tool's family, or an
    // admin-chosen pool, out of a cache several callers share. A reference the cache does not
    // hold raises rather than silently searching fewer parts.
    auto masMagnetics = references
        ? magneticAdviser.get_advised_magnetic(inputs, OpenMagnetics::magneticsCache.subset(references.value()), filterFlow, maximumNumberResults)
        : magneticAdviser.get_advised_magnetic(inputs, OpenMagnetics::magneticsCache.get(), filterFlow, maximumNumberResults);

    auto scoringsPerFilter = magneticAdviser.get_scorings();
    const auto& lossesNotEvaluable = magneticAdviser.get_losses_not_evaluable();
    const auto& judgedFrequencies = magneticAdviser.get_judged_frequencies();
    const auto& measuredFrequencies = magneticAdviser.get_measured_frequencies();

    json results = json();
    results["data"] = json::array();
    for (auto& [masMagnetic, scoring] : masMagnetics) {
        auto name = magnetic_reference(masMagnetic.get_magnetic());
        json result;
        json masJson;
        to_json(masJson, masMagnetic);
        if (!simulateResults) {
            // The loss filters leave the losses they ranked by in the Mas; they are not the simulation's (ABT #1562).
            masJson["outputs"] = json::array();
        }
        result["mas"] = masJson;
        result["scoring"] = scoring;
        if (name && scoringsPerFilter.count(*name)) {
            json filterScorings;
            for (auto& [filter, filterScore] : scoringsPerFilter[*name]) {
                filterScorings[std::string(magic_enum::enum_name(filter))] = filterScore;
            }
            result["scoringPerFilter"] = filterScorings;
        }
        // A part whose core material has no core-loss model is ranked without the loss filters
        // and returned without simulated outputs; this field says so, and why.
        if (name && lossesNotEvaluable.count(*name)) {
            result["lossesNotEvaluable"] = lossesNotEvaluable.at(*name);
        }
        // The requirement frequencies each frequency-wise filter judged this part on. IMPEDANCE
        // judges a minimumImpedance point inside the core material's tabulated mu(f) range on the
        // model, and outside it on the part's measured common-mode |Z| when the datasheet has one;
        // a point not listed here was not judged (neither passed nor failed).
        if (name && judgedFrequencies.count(*name)) {
            json judged;
            for (auto& [filter, frequencies] : judgedFrequencies.at(*name)) {
                judged[std::string(magic_enum::enum_name(filter))] = frequencies;
            }
            result["judgedFrequencies"] = judged;
        }
        // The subset of judgedFrequencies judged on the part's own measured data instead of the
        // model: IMPEDANCE judges a point outside the material's mu(f) range on the datasheet's
        // measured common-mode |Z| (zero-bias impedancePoints, log-log interpolated, never
        // extrapolated). An empty list: every judged point used the model.
        if (name && measuredFrequencies.count(*name)) {
            json measured;
            for (auto& [filter, frequencies] : measuredFrequencies.at(*name)) {
                measured[std::string(magic_enum::enum_name(filter))] = frequencies;
            }
            result["measuredFrequencies"] = measured;
        }
        results["data"].push_back(result);
    }

    sort(results["data"].begin(), results["data"].end(), [](json& b1, json& b2) {
        return b1["scoring"] > b2["scoring"];
    });
    results["failedCandidates"] = failed_candidates_to_json(magneticAdviser);

    return results;
}

json calculate_manufacturability_report(json masJson) {
    OpenMagnetics::Mas mas(masJson);
    OpenMagnetics::Manufacturability manufacturability;
    auto report = manufacturability.calculate_report(mas);
    json result;
    OpenMagnetics::to_json(result, report);
    return result;
}

json calculate_advised_sections(json masJson, json patternJson, int repetitions) {
    OpenMagnetics::Mas mas(masJson);
    std::vector<size_t> pattern;
    for (auto& elem : patternJson) {
        pattern.push_back(elem);
    }
    auto bobbin = mas.get_magnetic().get_coil().get_bobbin();
    if (std::holds_alternative<std::string>(bobbin)) {
        auto bobbinString = std::get<std::string>(bobbin);
        if (bobbinString == "Dummy") {
            mas.get_mutable_magnetic().get_mutable_coil().set_bobbin(
                OpenMagnetics::Bobbin::create_quick_bobbin(mas.get_mutable_magnetic().get_mutable_core()));
        }
    }
    for (size_t windingIndex = 0; windingIndex < mas.get_magnetic().get_coil().get_functional_description().size(); ++windingIndex) {
        mas.get_mutable_magnetic().get_mutable_coil().get_mutable_functional_description()[windingIndex].set_wire("Dummy");
    }
    auto sections = OpenMagnetics::CoilAdviser().get_advised_sections(mas, pattern, repetitions);
    json result = json::array();
    for (auto& section : sections) {
        json aux;
        to_json(aux, section);
        result.push_back(aux);
    }
    return result;
}

json calculate_advised_coil(json masJson) {
    OpenMagnetics::Settings::GetInstance().set_coil_delimit_and_compact(true);
    OpenMagnetics::Mas mas(masJson);
    for (size_t windingIndex = 0; windingIndex < mas.get_magnetic().get_coil().get_functional_description().size(); ++windingIndex) {
        mas.get_mutable_magnetic().get_mutable_coil().get_mutable_functional_description()[windingIndex].set_wire("Dummy");
    }
    mas.get_mutable_magnetic().get_mutable_coil().set_turns_description(std::nullopt);
    mas.get_mutable_magnetic().get_mutable_coil().set_layers_description(std::nullopt);
    mas.get_mutable_magnetic().get_mutable_coil().set_sections_description(std::nullopt);
    mas.get_mutable_magnetic().get_mutable_coil().set_groups_description(std::nullopt);
    OpenMagnetics::CoilAdviser coilAdviser;
    auto masMagneticsWithCoil = coilAdviser.get_advised_coil(mas, 1);
    if (masMagneticsWithCoil.size() > 0) {
        json result;
        to_json(result, masMagneticsWithCoil[0]);
        return result;
    }
    else {
        throw std::runtime_error("calculate_advised_coil: no coil found");
    }
}

json calculate_advised_wires(json windingJson, json sectionJson, json currentJson, json solidInsulationRequirementsJson, double temperature, uint8_t numberSections, size_t maximumNumberResults, bool usePlanarWires) {
    OpenMagnetics::Settings::GetInstance().set_coil_delimit_and_compact(true);
    OpenMagnetics::Winding winding(windingJson);
    OpenMagnetics::WireSolidInsulationRequirements wireSolidInsulationRequirements(solidInsulationRequirementsJson);
    Section section(sectionJson);
    SignalDescriptor current(currentJson);
    OpenMagnetics::WireAdviser wireAdviser;
    wireAdviser.set_wire_solid_insulation_requirements(wireSolidInsulationRequirements);
    std::vector<std::pair<OpenMagnetics::Winding, double>> windingsWithScoring;
    if (usePlanarWires) {
        windingsWithScoring = wireAdviser.get_advised_planar_wire(winding, section, current, temperature, numberSections, maximumNumberResults);
    }
    else {
        windingsWithScoring = wireAdviser.get_advised_wire(winding, section, current, temperature, numberSections, maximumNumberResults);
    }
    json results;
    results["data"] = json::array();
    for (auto& [w, scoring] : windingsWithScoring) {
        json result;
        json windingJson;
        to_json(windingJson, w);
        result["winding"] = windingJson;
        result["scoring"] = scoring;
        results["data"].push_back(result);
    }
    return results;
}

void register_adviser_bindings(py::module& m) {
    m.def("calculate_advised_cores", &calculate_advised_cores,
        R"pbdoc(
        Get recommended cores for given design requirements.
        
        Analyzes the input requirements and returns a ranked list of suitable cores
        based on the specified weights for cost, efficiency, and dimensions.
        
        Args:
            inputs_json: JSON object containing design requirements and operating points.
                         Should be processed using process_inputs() first.
            weights_json: JSON object with filter weights. Keys can be:
                         "COST", "EFFICIENCY", "DIMENSIONS" with float values 0-1.
            max_results: Maximum number of core recommendations to return.
            core_mode_json: Core selection mode - "available cores", "standard cores" or "custom cores".
        
        Returns:
            JSON object with "data" array containing ranked results.
            Each result has:
            - "mas": Mas object with magnetic data
            - "scoring": Overall float score
            - "scoringPerFilter": Object with individual scores per filter
              (e.g., {"COST": 0.8, "EFFICIENCY": 0.9, "DIMENSIONS": 0.7})
        
        Example:
            >>> inputs = PyMKF.process_inputs(raw_inputs)
            >>> weights = {"COST": 1, "EFFICIENCY": 1, "DIMENSIONS": 0.5}
            >>> result = PyMKF.calculate_advised_cores(inputs, weights, 10, "available cores")
            >>> for item in result["data"]:
            ...     print(f"Score: {item['scoring']}, Per filter: {item['scoringPerFilter']}")
        )pbdoc",
        py::arg("inputs_json"), py::arg("weights_json"), 
        py::arg("max_results"), py::arg("core_mode_json"),
        py::call_guard<py::gil_scoped_release>());
    
    m.def("calculate_advised_magnetics", &calculate_advised_magnetics,
        R"pbdoc(
        Get recommended complete magnetic designs for given requirements.
        
        Performs full magnetic design optimization including core selection,
        winding configuration, and all parameters. Returns complete Mas
        (Magnetic Assembly Specification) objects ready for manufacturing.
        
        Args:
            inputs_json: JSON object containing design requirements and operating points.
                         Should be processed using process_inputs() first.
            max_results: Maximum number of magnetic recommendations to return.
            core_mode_json: Core selection mode - "available cores", "standard cores" or "custom cores".
        
        Returns:
            JSON object with "data" array containing ranked results.
            Each result has:
            - "mas": Mas object with magnetic, inputs, and optionally outputs
            - "scoring": Overall float score
            - "scoringPerFilter": Object with individual scores per filter
              (e.g., {"COST": 0.8, "LOSSES": 0.9, "DIMENSIONS": 0.7})
        
        Example:
            >>> inputs = PyMKF.process_inputs(raw_inputs)
            >>> result = PyMKF.calculate_advised_magnetics(inputs, 5, "available cores")
            >>> for item in result["data"]:
            ...     print(f"Score: {item['scoring']}, Per filter: {item['scoringPerFilter']}")
        )pbdoc",
        py::arg("inputs_json"), py::arg("max_results"), py::arg("core_mode_json"),
        py::call_guard<py::gil_scoped_release>());

    m.def("calculate_advised_magnetics_with_filters", &calculate_advised_magnetics_with_filters,
        R"pbdoc(
        Fast custom magnetic design with a CALLER-SUPPLIED filter flow.

        Like calculate_advised_magnetics_fast(), but strictlyRequired filters in
        filter_flow_json DROP any wound candidate that fails them — e.g. add
        DC_CURRENT_DENSITY / EFFECTIVE_CURRENT_DENSITY so designed windings are
        current-density gated. Each filter op is
        {"filter": <TitleCaseName>, "invert": bool, "log": bool,
         "strictlyRequired": bool, "weight": float}.
        )pbdoc",
        py::arg("inputs_json"), py::arg("filter_flow_json"), py::arg("max_results"), py::arg("core_mode_json"),
        py::call_guard<py::gil_scoped_release>());

    m.def("calculate_advised_magnetics_fast", &calculate_advised_magnetics_fast,
        R"pbdoc(
        Get recommended complete magnetic designs using fast analytical mode.

        Performs rapid magnetic design exploration using analytical turn/gap
        calculation and simplified loss evaluation (DC ohmic + core losses only).
        Bypasses CoilAdviser optimization and full MagneticSimulator for speed.
        Results are sorted by ascending total losses (lower losses = better rank).

        Suitable for design space exploration and Pareto front generation.
        For production designs use calculate_advised_magnetics() instead.

        Args:
            inputs_json: JSON object containing design requirements and operating points.
                         Should be processed using process_inputs() first.
            max_results: Maximum number of magnetic recommendations to return.
            core_mode_json: Core selection mode - "available cores", "standard cores" or "custom cores".

        Returns:
            JSON object with "data" array containing results sorted by total losses.
            Each result has:
            - "mas": Mas object with magnetic, inputs, and outputs (losses data)
            - "scoring": Total losses value in watts (lower is better)

        Example:
            >>> inputs = PyMKF.process_inputs(raw_inputs)
            >>> result = PyMKF.calculate_advised_magnetics_fast(inputs, 5, "standard cores")
            >>> for item in result["data"]:
            ...     print(f"Total losses: {item['scoring']} W")
        )pbdoc",
        py::arg("inputs_json"), py::arg("max_results"), py::arg("core_mode_json"),
        py::call_guard<py::gil_scoped_release>());

    m.def("calculate_advised_magnetics_from_catalog", &calculate_advised_magnetics_from_catalog,
        R"pbdoc(
        Get recommended magnetics from a custom component catalog.
        
        Evaluates magnetic components from a user-provided catalog against
        the design requirements and returns ranked recommendations.
        
        Args:
            inputs_json: JSON object containing design requirements and operating points.
            catalog_json: JSON array of Magnetic objects to evaluate.
            max_results: Maximum number of recommendations to return.
        
        Returns:
            JSON object with "data" array containing ranked results.
            Each result has:
            - "mas": Mas object with magnetic data
            - "scoring": Overall float score
            - "scoringPerFilter": Object with individual scores per filter
            - "lossesNotEvaluable" (only on such parts): why this part's core losses could
              not be evaluated -- its core material carries no core-loss model. The part is
              ranked without any loss-based filter and returned without simulated outputs.
            - "judgedFrequencies" (only with a frequency-wise requirement): the requirement
              frequencies, in Hz, each such filter judged the part on, keyed by filter enum
              name, e.g. {"IMPEDANCE": [150000.0, 1000000.0, 30000000.0]}. IMPEDANCE judges a
              minimumImpedance point inside the core material's tabulated mu(f) range on the
              model, and outside it on the part's own measured common-mode |Z| (datasheet
              impedancePoints with no DC bias, log|Z| vs log f interpolated between the
              bracketing measured points, never extrapolated); a point covered by neither is
              not listed and was not judged (neither passed nor failed), and the IMPEDANCE
              score is the mean over the listed points.
            - "measuredFrequencies" (only with a frequency-wise requirement): the subset of
              "judgedFrequencies" judged on the measured data, keyed the same way, e.g.
              {"IMPEDANCE": [30000000.0]}; an empty list means every judged point used the model.
            And a "failedCandidates" array next to "data": one {"reference", "error"} per
            candidate the search excluded: a filter or the final simulation raised (e.g.
            IMPEDANCE when no minimumImpedance point lies inside the material's mu(f) range),
            or the LOSS_MODEL_FREQUENCY_SPAN gate excluded it because an operating frequency
            lies outside its material's fitted core-loss span while the flow or the final
            simulation computes core losses. Such a candidate is not ranked; this names it
            and the reason instead of dropping it silently.

        Example:
            >>> inputs = PyMKF.process_inputs(raw_inputs)
            >>> catalog = [magnetic1, magnetic2, magnetic3]
            >>> result = PyMKF.calculate_advised_magnetics_from_catalog(inputs, catalog, 5)
            >>> for item in result["data"]:
            ...     print(f"Score: {item['scoring']}, Per filter: {item['scoringPerFilter']}")
        )pbdoc",
        py::arg("inputs_json"), py::arg("catalog_json"), py::arg("max_results"),
        py::call_guard<py::gil_scoped_release>());
    
    m.def("calculate_advised_magnetics_from_cache", &calculate_advised_magnetics_from_cache,
        R"pbdoc(
        Get recommended magnetics from previously cached designs.
        
        Evaluates cached magnetic designs against the requirements using
        a custom filter flow for advanced filtering operations.
        
        Args:
            inputs_json: JSON object containing design requirements and operating points.
            filter_flow_json: JSON array of MagneticFilterOperation objects defining
                              the filtering pipeline.
            max_results: Maximum number of recommendations to return.
            references: Optional list of cached references (manufacturerInfo.reference) to
                        search instead of the whole cache. Raises
                        PyOpenMagnetics.EngineError naming any reference the cache does not
                        hold. The cache may hold datasheet-only parts (no core, no coil):
                        they are ranked on the filters that apply to them.
            simulate_results: True (default) returns each modelled part with its simulated
                        outputs (losses, temperature). False returns the ranking and the
                        per-filter scores only -- much faster over many results -- and a part
                        whose simulation would fail is then returned rather than dropped.
                        The simulation computes core losses at every operating point, so with
                        True a part whose material's core-loss fit does not cover an operating
                        frequency (e.g. a 50 Hz mains point) is excluded and listed in
                        failedCandidates; with False and no loss-based filter it is kept.
        
        Returns:
            JSON object with "data" array containing ranked results.
            Raises PyOpenMagnetics.EngineError if the cache is empty.
            Each result has:
            - "mas": Mas object with magnetic data
            - "scoring": Overall float score
            - "scoringPerFilter": Object with individual scores per filter
            - "lossesNotEvaluable" (only on such parts): why this part's core losses could
              not be evaluated -- its core material carries no core-loss model. The part is
              ranked on the filters that apply to it, with no loss-based filter scored, and
              is returned without simulated outputs.
            - "judgedFrequencies" (only with a frequency-wise requirement): the requirement
              frequencies, in Hz, each such filter judged the part on, keyed by filter enum
              name, e.g. {"IMPEDANCE": [150000.0, 1000000.0, 30000000.0]}. IMPEDANCE judges a
              minimumImpedance point inside the core material's tabulated mu(f) range on the
              model, and outside it on the part's own measured common-mode |Z| (datasheet
              impedancePoints with no DC bias, log|Z| vs log f interpolated between the
              bracketing measured points, never extrapolated); a point covered by neither is
              not listed and was not judged (neither passed nor failed), and the IMPEDANCE
              score is the mean over the listed points.
            - "measuredFrequencies" (only with a frequency-wise requirement): the subset of
              "judgedFrequencies" judged on the measured data, keyed the same way, e.g.
              {"IMPEDANCE": [30000000.0]}; an empty list means every judged point used the model.
            And a "failedCandidates" array next to "data": one {"reference", "error"} per
            candidate the search excluded: a filter or the final simulation raised (e.g.
            IMPEDANCE when no minimumImpedance point lies inside the material's mu(f) range),
            or the LOSS_MODEL_FREQUENCY_SPAN gate excluded it because an operating frequency
            lies outside its material's fitted core-loss span while the flow or the final
            simulation computes core losses. Such a candidate is not ranked; this names it
            and the reason instead of dropping it silently.
        
        Note:
            Cache must be populated before calling this function.
            Raises PyOpenMagnetics.EngineError if the cache is empty.
        )pbdoc",
        py::arg("inputs_json"), py::arg("filter_flow_json"), py::arg("max_results"), py::arg("references") = py::none(), py::arg("simulate_results") = true,
        py::call_guard<py::gil_scoped_release>());

    m.def("calculate_manufacturability_report", &calculate_manufacturability_report,
        R"pbdoc(
        Run the design-for-manufacturing rule pack over a MAS design.

        Encodes as checks the public Wuerth Elektronik DFM guidance (ABT #1177, WP8). The rule
        numbers and the source that states each of them live in MKF's src/data/dfm_rules.json.
        Nothing in the design is changed; this is a report.

        Args:
            mas: A full MAS object (inputs + magnetic).

        Returns:
            JSON object with:
            - "findings": one entry per rule R1..R17, each with "ruleId", "title", "status",
              "message", "source", and where they exist "measuredValue", "thresholdValue",
              "unit", "scope", "reason".
            - "numberPass" / "numberWarnings" / "numberFails" / "numberNotEvaluated" /
              "numberNotApplicable" / "numberInformational".

            "status" is one of PASS, WARNING, FAIL, INFORMATIONAL, NOT_APPLICABLE,
            NOT_EVALUATED. NOT_EVALUATED always carries a "reason": a rule that cannot be
            evaluated says so rather than defaulting to a pass. Rules R2, R3, R4, R10, R11,
            R14 and R16 are owned by other work packages and report NOT_EVALUATED with the
            owning work package as the reason.

        Example:
            >>> report = PyMKF.calculate_manufacturability_report(mas)
            >>> [f["ruleId"] for f in report["findings"] if f["status"] == "WARNING"]
        )pbdoc",
        py::arg("mas"),
        py::call_guard<py::gil_scoped_release>());

    m.def("calculate_advised_sections", &calculate_advised_sections,
        "Get advised coil sections.",
        py::arg("mas"), py::arg("pattern"), py::arg("repetitions"),
        py::call_guard<py::gil_scoped_release>());

    m.def("calculate_advised_coil", &calculate_advised_coil,
        "Get full coil design advice.",
        py::arg("mas"),
        py::call_guard<py::gil_scoped_release>());

    m.def("calculate_advised_wires", &calculate_advised_wires,
        "Get wire selection advice.",
        py::arg("winding"), py::arg("section"), py::arg("current"),
        py::arg("solid_insulation_requirements"), py::arg("temperature"), py::arg("number_sections"),
        py::arg("max_results"), py::arg("use_planar_wires") = false,
        py::call_guard<py::gil_scoped_release>());
}

} // namespace PyMKF
