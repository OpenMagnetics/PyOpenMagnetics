cmake_minimum_required(VERSION 3.15...3.26)
project(${SKBUILD_PROJECT_NAME} LANGUAGES CXX)

set(PYBIND11_NEWPYTHON ON)

option(BUILD_TESTS      "Build tests"    OFF)
option(BUILD_EXAMPLES   "Build examples" OFF)
option(UTPP_INCLUDE_TESTS_IN_BUILD   "Build tests" OFF)
option(MKF_INCLUDE_TESTS      "Build tests"    OFF)
option(BUILD_TESTS      "Build tests"    OFF)
option(BUILD_EXAMPLES   "Build examples" OFF)
option(BUILD_DEMO   "Build examples" FALSE)
option(HAVE_LAPACK   "HAVE_LAPACK" 0)

set(CMAKE_CXX_STANDARD 23) 
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /bigobj")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /Ox")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W0")
    set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
else ()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wno-deprecated-declarations -Wno-unused-parameter -Wno-switch")
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)

    # set(CMAKE_BUILD_TYPE MinSizeRel)
    # set(CMAKE_BUILD_TYPE Release)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)

    # Enable Link Time Optimization to reduce binary size
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION FALSE)  # TEMP: disable LTO (OOM)

    # Wheel/CI build: -O2 (Alf, 2026-10-28, ABT #2124: at -O1 the thermal network's elimination ran as a
    # scalar loop and was 43% of a catalogue search). Still the baseline x86-64 target with no -march, so no
    # FMA contraction: results are not expected to change from -O1. -g is
    # intentionally dropped — full debug info on the large pybind11 + json
    # translation units (converter.cpp is ~6k lines) balloons RAM during
    # compile and OOM-kills CI runners (exit 143). Frame pointers are kept
    # for usable backtraces. We REPLACE (not append) the flags so the -g in
    # the default RelWithDebInfo flags is stripped too. For local debugging
    # with symbols, re-add -g here.
    set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-O2 -DNDEBUG -fno-omit-frame-pointer")
endif()

# quicktype is pinned here, and the globally installed one is not used: 24 and later name the MAS classes differently
# (ColumnElement -> ColumnData), and the code of MKF and of these bindings uses the names below. 23.2.6 generates the same
# classes as the 23.0.170 MKF pins, with the enum's name in its error messages (23.0.170 prints "[object Object]").
set(QUICKTYPE_VERSION "23.2.6" CACHE STRING "Pinned quicktype version (24 and later rename the MAS classes)")
set(QUICKTYPE_CMD npx -y quicktype@${QUICKTYPE_VERSION})

SET(MAS_DIRECTORY "${CMAKE_BINARY_DIR}/MAS/")
# quicktype does not create the output directory; a FRESH build dir has no MAS/ yet
# (mirrors the CAS_DIRECTORY MAKE_DIRECTORY below).
file(MAKE_DIRECTORY "${MAS_DIRECTORY}")
if(DEFINED ENV{LOCAL_MKF_DIR})
    SET(LOCAL_MKF_MAS TRUE)
    SET(MAS_DIR "${PROJECT_SOURCE_DIR}/_mas_local")
    SET(MKF_DIR "${PROJECT_SOURCE_DIR}/_mkf_local")
else()
    SET(LOCAL_MKF_MAS FALSE)
    SET(MAS_DIR "${CMAKE_BINARY_DIR}/_deps/mas-src")
    SET(MKF_DIR "${CMAKE_BINARY_DIR}/_deps/mkf-src")
endif()
SET(FETCHCONTENT_QUIET FALSE)

message(STATUS MAS_DIRECTORY)
message(STATUS ${MAS_DIRECTORY})
message(STATUS MAS_DIR)
message(STATUS ${MAS_DIR})
message(STATUS MKF_DIR)
message(STATUS ${MKF_DIR})

include(FetchContent)

message(STATUS "Fetching https://github.com/nlohmann/json.git")
FetchContent_Declare(json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG  tags/v3.11.3
    GIT_PROGRESS TRUE
    )
FetchContent_MakeAvailable(json)
include_directories("${CMAKE_BINARY_DIR}/_deps/json-src/include/nlohmann/")
include_directories("${CMAKE_BINARY_DIR}/_deps/json-src/include/")

message(STATUS "Fetching pybind11")
FetchContent_Declare(pybind11
        GIT_REPOSITORY https://github.com/pybind/pybind11.git)

message(STATUS "Fetching pybind11_json")
FetchContent_Declare(pybind11_json
        GIT_REPOSITORY https://github.com/pybind/pybind11_json.git)

FetchContent_MakeAvailable( pybind11 pybind11_json)
include_directories("${CMAKE_BINARY_DIR}/_deps/pybind11-src/include/")
include_directories("${CMAKE_BINARY_DIR}/_deps/pybind11_json-src/include/")

message(STATUS "Fetching spline")
FetchContent_Declare(spline
    GIT_REPOSITORY https://github.com/AlfVII/spline.git)
FetchContent_MakeAvailable(spline)
include_directories("${CMAKE_BINARY_DIR}/_deps/spline-src/src")
    
FetchContent_Declare(levmar
    GIT_REPOSITORY https://github.com/AlfVII/levmar.git
    GIT_TAG main)
FetchContent_MakeAvailable(levmar)
include_directories("${CMAKE_BINARY_DIR}/_deps/levmar-src")

FetchContent_Declare(svg
    GIT_REPOSITORY https://github.com/AlfVII/svg)
FetchContent_MakeAvailable(svg)
include_directories("${CMAKE_BINARY_DIR}/_deps/svg-src/src")

message(STATUS "Fetching magic-enum")
FetchContent_Declare(magic-enum
    GIT_REPOSITORY https://github.com/Neargye/magic_enum
    GIT_TAG  tags/v0.9.6)
FetchContent_MakeAvailable(magic-enum)
include_directories("${CMAKE_BINARY_DIR}/_deps/magic-enum-src/include/magic_enum")

FetchContent_Declare(rapidfuzz
  GIT_REPOSITORY https://github.com/rapidfuzz/rapidfuzz-cpp.git
  GIT_TAG main)
FetchContent_MakeAvailable(rapidfuzz)

message(STATUS "Fetching Eigen")
FetchContent_Declare(eigen
  GIT_REPOSITORY https://gitlab.com/libeigen/eigen.git
  GIT_TAG 3.4.0
  GIT_PROGRESS TRUE
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(eigen)
include_directories("${CMAKE_BINARY_DIR}/_deps/eigen-src")

if(NOT LOCAL_MKF_MAS)
    message(STATUS "Fetching MKF")
    # --------------------------------------------------------------------
    # MKF tracks main (ABT #73 resolved).
    #
    # MKF main deleted converter_models and links the Kirchhoff converter-model
    # library (libKirchhoffApi.so) via KirchhoffBridge.cpp. The vendored build
    # globs MKF's .cpp into the PyOpenMagnetics module, so it needs that .so at
    # link time — which the Kirchhoff ExternalProject wired below (mirroring
    # MKF's own MKF_USE_KIRCHHOFF) now provides. Kirchhoff and its AAS/PSMA
    # siblings are published, so a clean checkout resolves the whole tree. The
    # earlier 2ae859dc SHA pin (pre-converter_models-deletion) is no longer
    # needed now that the Kirchhoff lib build is wired in — the prerequisite the
    # old pin comment named. Tracks main so MKF fixes reach the wheel.
    set(MKF_GIT_TAG "main"
        CACHE STRING "MKF git ref for the vendored PyOM build")
    # Force fresh clone by using a unique timestamp - update this when the pin changes
    set(MKF_FORCE_REFRESH "2026-12-20-mkf-ec967f0a")
    # Tell MKF to disable matplotplusplus and use SVG-based Painter instead
    set(INCLUDE_PYMKF ON CACHE BOOL "Build Python interface" FORCE)
    # GIT_SUBMODULES_RECURSE pulls in CAS/PEAS (added 2026-04 alongside the
    # ExtraComponentsMode API). MAS is also a submodule of MKF but PyMKF
    # fetches it independently below for fast-update reasons; CAS/PEAS only
    # exist as MKF submodules, so we need them populated under MKF/.
    # NOTE: we cannot use GIT_SHALLOW with GIT_SUBMODULES — shallow clone
    # skips submodule init. Drop the shallow flag for MKF so CAS/PEAS/
    # cci_coords are actually checked out. cci_coords MUST stay in this
    # list — the CCI generator reads from MKF/cci_coords/coordinates/.
    # MAS is fetched separately below (not a sub-fetch of MKF here) so
    # leave it out, otherwise FetchContent doubles the clone.
    FetchContent_Declare(MKF
            GIT_REPOSITORY https://github.com/OpenMagnetics/MKF.git
            GIT_TAG ${MKF_GIT_TAG}
            GIT_PROGRESS TRUE
            GIT_SUBMODULES "CAS" "PEAS" "cci_coords"
            GIT_SUBMODULES_RECURSE TRUE)

    message(STATUS "Fetching mas")
    # Skip Git LFS to avoid bandwidth quota issues - data files are optional for build
    set(ENV{GIT_LFS_SKIP_SMUDGE} "1")
    # Force fresh clone by using a unique timestamp - update this when MAS changes
    set(MAS_FORCE_REFRESH "2026-08-24-v1.7.5-mas-a24e724")
    FetchContent_Declare(
           mas
           GIT_REPOSITORY https://github.com/OpenMagnetics/MAS.git
           GIT_TAG main
           GIT_SHALLOW TRUE)

    message(STATUS "Fetching Properties mas")
    FetchContent_GetProperties(mas)
    message(STATUS "Fetching Properties MKF")
    FetchContent_GetProperties(MKF)
    message(STATUS "MAS_POPULATED: ${MAS_POPULATED}")
    message(STATUS "MKF_POPULATED: ${MKF_POPULATED}")

    # Always delete and repopulate MAS to ensure we get the latest. The subbuild
    # dir must go too: its stamp files survive the source deletion and make the
    # next populate run a git "update" step inside the freshly-emptied mas-src,
    # which fails with "fatal: not a git repository".
    if(EXISTS ${CMAKE_BINARY_DIR}/_deps/mas-src)
        message(STATUS "Removing old MAS source to force fresh clone")
        file(REMOVE_RECURSE ${CMAKE_BINARY_DIR}/_deps/mas-src)
        file(REMOVE_RECURSE ${CMAKE_BINARY_DIR}/_deps/mas-subbuild)
    endif()
    message(STATUS "Populating MAS")
    FetchContent_Populate(mas)
    # Show git log to verify version
    execute_process(
        COMMAND git -C ${mas_SOURCE_DIR} log --oneline -1
        OUTPUT_VARIABLE MAS_GIT_LOG
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_VARIABLE MAS_GIT_ERROR
    )
    message(STATUS "MAS version: ${MAS_GIT_LOG}")
    if(MAS_GIT_ERROR)
        message(STATUS "MAS git error: ${MAS_GIT_ERROR}")
    endif()
    # Resolve the MAS commit for the wheel's _build_info.py (ABT #601).
    execute_process(
        COMMAND git -C ${mas_SOURCE_DIR} rev-parse HEAD
        OUTPUT_VARIABLE MAS_GIT_HEAD
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )

    # Always delete and repopulate MKF so the checkout matches ${MKF_GIT_TAG}
    # exactly, mirroring the MAS refresh above. FetchContent will NOT re-checkout
    # an already-cloned source dir when the pin changes, so a persisted build dir
    # (incremental CI cache, or a local build that previously tracked main) would
    # otherwise keep a STALE MKF checkout at the wrong SHA — e.g. a main tip that
    # needs the unpublished libKirchhoffApi.so and fails to link (ABT #73).
    if(EXISTS ${CMAKE_BINARY_DIR}/_deps/mkf-src)
        message(STATUS "Removing old MKF source to force fresh checkout at ${MKF_GIT_TAG}")
        file(REMOVE_RECURSE ${CMAKE_BINARY_DIR}/_deps/mkf-src)
        # Same stamp-staleness hazard as the MAS subbuild above.
        file(REMOVE_RECURSE ${CMAKE_BINARY_DIR}/_deps/mkf-subbuild)
    endif()
    message(STATUS "Populating MKF")
    FetchContent_Populate(MKF)
    # Show git log AND assert the checkout is exactly the pinned SHA. A silent
    # drift here would resurface the libKirchhoffApi.so link failure ABT #73
    # guards against, so fail LOUDLY at configure time instead.
    execute_process(
        COMMAND git -C ${mkf_SOURCE_DIR} rev-parse HEAD
        OUTPUT_VARIABLE MKF_GIT_HEAD
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_VARIABLE MKF_GIT_ERROR
    )
    message(STATUS "MKF version: ${MKF_GIT_HEAD}")
    if(MKF_GIT_ERROR)
        message(STATUS "MKF git error: ${MKF_GIT_ERROR}")
    endif()
    # Only assert when the pin is a full 40-char SHA (a branch/tag ref can't be
    # compared to a resolved HEAD; that path is opt-in and the builder owns it).
    string(LENGTH "${MKF_GIT_TAG}" _mkf_pin_len)
    if(_mkf_pin_len EQUAL 40 AND NOT "${MKF_GIT_HEAD}" STREQUAL "${MKF_GIT_TAG}")
        message(FATAL_ERROR
            "Vendored PyOM built MKF at ${MKF_GIT_HEAD} but the pin is "
            "${MKF_GIT_TAG} (ABT #73). Delete ${CMAKE_BINARY_DIR}/_deps/mkf-src "
            "and reconfigure, or fetch the pinned commit.")
    endif()

    message(STATUS ${MAS_SOURCE_DIR})
else()
    message(STATUS "Using local MKF at ${MKF_DIR}")
    message(STATUS "Using local MAS at ${MAS_DIR}")
    # Local-checkout builds still record their engine commits (ABT #601).
    execute_process(
        COMMAND git -C ${MKF_DIR} rev-parse HEAD
        OUTPUT_VARIABLE MKF_GIT_HEAD
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    execute_process(
        COMMAND git -C ${MAS_DIR} rev-parse HEAD
        OUTPUT_VARIABLE MAS_GIT_HEAD
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
endif()

# ABT #601: bake the resolved MKF/MAS commits into the package so a wheel is
# self-describing (PyOpenMagnetics.__mkf_commit__ / __mas_commit__). Before this,
# MKF_GIT_HEAD was only message(STATUS)-ed to the CMake log and provenance could
# not be recovered from an install. Fail loudly rather than shipping a wheel with
# unknown provenance.
if(NOT MKF_GIT_HEAD OR NOT MAS_GIT_HEAD)
    message(FATAL_ERROR
        "Could not resolve MKF/MAS commits for _build_info.py "
        "(MKF_GIT_HEAD='${MKF_GIT_HEAD}', MAS_GIT_HEAD='${MAS_GIT_HEAD}'). "
        "The MKF/MAS source dirs must be git checkouts (ABT #601).")
endif()
configure_file(_packaging/_build_info.py.in "${CMAKE_BINARY_DIR}/_build_info.py" @ONLY)

message(STATUS "Compiling MAS")


# Every schema the generated header is built from — the DEPENDS list below.
file(GLOB_RECURSE MAS_SCHEMA_FILES CONFIGURE_DEPENDS "${MAS_DIR}/schemas/*.json")
file(GLOB_RECURSE PEAS_SCHEMA_FILES CONFIGURE_DEPENDS "${MKF_DIR}/PEAS/schemas/*.json")

add_custom_command(
  OUTPUT "${MAS_DIRECTORY}/MAS.hpp"
  # Force regeneration by removing output first
  COMMAND ${CMAKE_COMMAND} -E remove -f ${MAS_DIRECTORY}/MAS.hpp
  COMMAND ${QUICKTYPE_CMD} -l c++ -s schema ${MAS_DIR}/schemas/MAS.json
    # PEAS schemas: MAS main ($id https://psma.com/mas/...) now $refs shared
    # PEAS primitives (https://psma.com/peas/...). quicktype resolves those
    # external $refs by $id from sources passed with -S, so the PEAS schemas
    # must be fed in here. PEAS is an MKF submodule at ${MKF_DIR}/PEAS.
    -S ${MKF_DIR}/PEAS/schemas/utils.json
    -S ${MKF_DIR}/PEAS/schemas/inputs/operatingPointExcitation.json
    -S ${MKF_DIR}/PEAS/schemas/outputs/insulationCoordination.json
    # outputBase.json must precede/accompany lossElementPerHarmonic.json: the
    # latter's allOf[0] is {"$ref": "./outputBase.json"}. On Linux quicktype
    # resolves that relative ref off the file path, but on Windows the file-URI
    # resolution yields an empty URI ("Could not fetch schema") and the build
    # fails. Feeding outputBase.json as a source lets quicktype resolve it by
    # $id (https://psma.com/peas/outputs/outputBase.json) on every platform.
    -S ${MKF_DIR}/PEAS/schemas/outputs/outputBase.json
    -S ${MKF_DIR}/PEAS/schemas/outputs/lossElementPerHarmonic.json
    -S ${MAS_DIR}/schemas/magnetic.json
    -S ${MAS_DIR}/schemas/magnetic/core.json
    -S ${MAS_DIR}/schemas/magnetic/coil.json
    -S ${MAS_DIR}/schemas/utils.json
    -S ${MAS_DIR}/schemas/magnetic/core/gap.json
    -S ${MAS_DIR}/schemas/magnetic/core/shape.json
    -S ${MAS_DIR}/schemas/magnetic/core/material.json
    -S ${MAS_DIR}/schemas/magnetic/core/coating.json
    -S ${MAS_DIR}/schemas/magnetic/insulation/material.json
    -S ${MAS_DIR}/schemas/magnetic/insulation/wireCoating.json
    -S ${MAS_DIR}/schemas/magnetic/bobbin.json
    -S ${MAS_DIR}/schemas/magnetic/core/piece.json
    -S ${MAS_DIR}/schemas/magnetic/core/spacer.json
    -S ${MAS_DIR}/schemas/magnetic/wire/basicWire.json
    -S ${MAS_DIR}/schemas/magnetic/wire/round.json
    -S ${MAS_DIR}/schemas/magnetic/wire/rectangular.json
    -S ${MAS_DIR}/schemas/magnetic/wire/foil.json
    -S ${MAS_DIR}/schemas/magnetic/wire/planar.json
    -S ${MAS_DIR}/schemas/magnetic/wire/litz.json
    -S ${MAS_DIR}/schemas/magnetic/wire/material.json
    -S ${MAS_DIR}/schemas/magnetic/wire.json
    -S ${MAS_DIR}/schemas/utils.json
    -S ${MAS_DIR}/schemas/magnetic/insulation/wireCoating.json
    -S ${MAS_DIR}/schemas/magnetic/insulation/material.json
    -S ${MAS_DIR}/schemas/inputs.json
    -S ${MAS_DIR}/schemas/outputs.json
    -S ${MAS_DIR}/schemas/outputs/coreLossesOutput.json
    -S ${MAS_DIR}/schemas/inputs/designRequirements.json
    -S ${MAS_DIR}/schemas/inputs/operatingConditions.json
    -S ${MAS_DIR}/schemas/inputs/operatingPoint.json
    # operatingPointExcitation moved from MAS to PEAS (MAS 76d5e9e "consolidate on PEAS");
    # the PEAS copy is already fed above (${MKF_DIR}/PEAS/schemas/inputs/operatingPointExcitation.json).
    -S ${MAS_DIR}/schemas/inputs/topologies/flyback.json
    -S ${MAS_DIR}/schemas/inputs/topologies/currentTransformer.json
    -S ${MAS_DIR}/schemas/inputs/topologies/boost.json
    -S ${MAS_DIR}/schemas/inputs/topologies/buck.json
    -S ${MAS_DIR}/schemas/inputs/topologies/forward.json
    -S ${MAS_DIR}/schemas/inputs/topologies/isolatedBuck.json
    -S ${MAS_DIR}/schemas/inputs/topologies/isolatedBuckBoost.json
    -S ${MAS_DIR}/schemas/inputs/topologies/pushPull.json
    -S ${MAS_DIR}/schemas/inputs/topologies/dualActiveBridge.json
    -S ${MAS_DIR}/schemas/inputs/topologies/llcResonant.json
    -S ${MAS_DIR}/schemas/inputs/topologies/cllcResonant.json
    -S ${MAS_DIR}/schemas/inputs/topologies/clllcResonant.json
    -S ${MAS_DIR}/schemas/inputs/topologies/phaseShiftedFullBridge.json
    -S ${MAS_DIR}/schemas/inputs/topologies/phaseShiftedHalfBridge.json
    -S ${MAS_DIR}/schemas/inputs/topologies/powerFactorCorrection.json
    -S ${MAS_DIR}/schemas/inputs/topologies/commonModeChoke.json
    -S ${MAS_DIR}/schemas/inputs/topologies/differentialModeChoke.json
    -S ${MAS_DIR}/schemas/inputs/topologies/asymmetricHalfBridge.json
    -S ${MAS_DIR}/schemas/inputs/topologies/cuk.json
    -S ${MAS_DIR}/schemas/inputs/topologies/sepic.json
    -S ${MAS_DIR}/schemas/inputs/topologies/zeta.json
    -S ${MAS_DIR}/schemas/inputs/topologies/weinberg.json
    -S ${MAS_DIR}/schemas/inputs/topologies/fourSwitchBuckBoost.json
    -S ${MAS_DIR}/schemas/inputs/topologies/seriesResonant.json
    -S ${MAS_DIR}/schemas/inputs/topologies/vienna.json
    -o ${MAS_DIRECTORY}/MAS.hpp --namespace MAS --source-style single-source --type-style pascal-case --member-style underscore-case --enumerator-style upper-underscore-case --no-boost
  # WITHOUT THIS, CMake treats MAS.hpp as up to date forever once the file
  # exists: no dependency is declared, so the schemas can change and the header
  # silently keeps stale members. That is how a 6 July MAS.hpp survived a 28 July
  # schema and broke MKF's Coil.h on Winding::set_winding_window — the schema had
  # `windingWindow`, the generated class did not. (The `remove -f` above does NOT
  # help: it runs only once CMake has already decided to regenerate.)
  # Globbed rather than repeating the ~80-entry -S list, which would drift out of
  # sync with it; CONFIGURE_DEPENDS also re-globs when a schema file is added.
  DEPENDS ${MAS_SCHEMA_FILES} ${PEAS_SCHEMA_FILES}
  USES_TERMINAL)

add_custom_target(PyMASGeneration
                  /bin/echo "RUNNING PyMASGeneration"
                  DEPENDS "${MAS_DIRECTORY}/MAS.hpp")

# ──────────────────────────────────────────────────────────────────
# CAS.hpp generation (mirrors MKF/CMakeLists.txt:419-451)
# CAS = Capacitor Adviser Schema. PEAS = Power Element Adviser Schema.
# Both are submodules of MKF (added 2026-04). MKF/Topology.h #includes
# <CAS.hpp> for the get_extra_components_inputs API; we must generate
# the header here so PyOpenMagnetics's TU sees it.
# ──────────────────────────────────────────────────────────────────
set(CAS_DIRECTORY "${CMAKE_BINARY_DIR}/CAS/")
set(CAS_DIR "${MKF_DIR}/CAS")
set(PEAS_DIR "${MKF_DIR}/PEAS")
file(MAKE_DIRECTORY "${CAS_DIRECTORY}")

add_custom_command(
  OUTPUT "${CAS_DIRECTORY}/CAS.hpp"
  COMMAND ${CMAKE_COMMAND} -E remove -f "${CAS_DIRECTORY}/CAS.hpp"
  COMMAND ${QUICKTYPE_CMD} -l c++ -s schema ${CAS_DIR}/schemas/inputs.json
    -S ${CAS_DIR}/schemas/inputs/designRequirements.json
    # designRequirements.allowedTechnologies $refs ../capacitor.json#/$defs/technology; feed it as a
    # source so Windows quicktype resolves it by $id (relative file-URI resolution fails on Windows).
    -S ${CAS_DIR}/schemas/capacitor.json
    -S ${PEAS_DIR}/schemas/utils.json
    -S ${PEAS_DIR}/schemas/inputs/twoTerminalOperatingPoint.json
    -S ${PEAS_DIR}/schemas/inputs/operatingConditions.json
    -S ${PEAS_DIR}/schemas/inputs/operatingPointExcitation.json
    -o ${CAS_DIRECTORY}/CAS.hpp --namespace CAS --source-style single-source
    --type-style pascal-case --member-style underscore-case
    --enumerator-style upper-underscore-case --no-boost
    --top-level Inputs
  DEPENDS
    "${CAS_DIR}/schemas/inputs.json"
    "${CAS_DIR}/schemas/inputs/designRequirements.json"
    "${PEAS_DIR}/schemas/utils.json"
    "${PEAS_DIR}/schemas/inputs/twoTerminalOperatingPoint.json"
    "${PEAS_DIR}/schemas/inputs/operatingConditions.json"
    "${PEAS_DIR}/schemas/inputs/operatingPointExcitation.json"
  USES_TERMINAL)

add_custom_target(PyCASGeneration
                  /bin/echo "RUNNING PyCASGeneration"
                  DEPENDS "${CAS_DIRECTORY}/CAS.hpp")
add_dependencies(PyCASGeneration PyMASGeneration)
include_directories("${CAS_DIRECTORY}")

message(STATUS "Compiling PyOpenMagnetics with modular structure")
file(GLOB SOURCES src/*.cpp
    ${MKF_DIR}/src/*.cpp
    ${MKF_DIR}/src/advisers/*.cpp
    ${MKF_DIR}/src/constructive_models/*.cpp
    ${MKF_DIR}/src/converter_models/*.cpp
    ${MKF_DIR}/src/physical_models/*.cpp
    ${MKF_DIR}/src/processors/*.cpp
    ${MKF_DIR}/src/support/*.cpp
    )

# MKF parses its MAS databases with simdjson (src/support/FastJsonParse.cpp), compiled from the single-header
# amalgamation as in MKF's own CMakeLists.txt; only those two files see its header.
if(EXISTS "${MKF_DIR}/src/support/FastJsonParse.cpp")
    FetchContent_Declare(simdjson
        GIT_REPOSITORY https://github.com/simdjson/simdjson.git
        GIT_TAG  tags/v5.0.5
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR singleheader-not-a-cmake-project)
    FetchContent_MakeAvailable(simdjson)
    list(APPEND SOURCES "${simdjson_SOURCE_DIR}/singleheader/simdjson.cpp")
    set_source_files_properties("${simdjson_SOURCE_DIR}/singleheader/simdjson.cpp" "${MKF_DIR}/src/support/FastJsonParse.cpp"
        PROPERTIES INCLUDE_DIRECTORIES "${simdjson_SOURCE_DIR}/singleheader")
endif()

# converter.cpp is now a thin shim over the Kirchhoff string API (libKirchhoffApi) — re-enabled.

set(CCI_GENERATED_CPP "${CMAKE_BINARY_DIR}/generated/CciCoordinatesData.cpp")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(
    OUTPUT "${CCI_GENERATED_CPP}"
    COMMAND "${Python3_EXECUTABLE}"
            "${MKF_DIR}/scripts/generate_cci_data.py"
            "${MKF_DIR}/cci_coords"
            "${CCI_GENERATED_CPP}"
    DEPENDS "${MKF_DIR}/scripts/generate_cci_data.py"
    COMMENT "Generating embedded CCI coordinates"
    VERBATIM)
add_custom_target(cci_data_gen DEPENDS "${CCI_GENERATED_CPP}")
list(APPEND SOURCES "${CCI_GENERATED_CPP}")

message(STATUS SOURCES)
message(STATUS ${SOURCES})
pybind11_add_module(PyOpenMagnetics ${SOURCES})

add_dependencies(PyOpenMagnetics PyMASGeneration PyCASGeneration cci_data_gen)

target_link_libraries(PyOpenMagnetics PUBLIC nlohmann_json::nlohmann_json levmar rapidfuzz::rapidfuzz)

file(DOWNLOAD "https://raw.githubusercontent.com/vector-of-bool/cmrc/master/CMakeRC.cmake"
                 "${CMAKE_BINARY_DIR}/CMakeRC.cmake")
include("${CMAKE_BINARY_DIR}/CMakeRC.cmake")

include_directories("${MKF_DIR}/")

cmrc_add_resource_library(insulation_standards ALIAS data::insulation_standards NAMESPACE insulationData WHENCE ${MKF_DIR}/ ${MKF_DIR}/src/data/insulation_standards/IEC_60664-1.json ${MKF_DIR}/src/data/insulation_standards/IEC_60664-4.json ${MKF_DIR}/src/data/insulation_standards/IEC_60664-5.json ${MKF_DIR}/src/data/insulation_standards/IEC_62368-1.json ${MKF_DIR}/src/data/insulation_standards/IEC_61558-1.json ${MKF_DIR}/src/data/insulation_standards/IEC_61558-2-16.json ${MKF_DIR}/src/data/insulation_standards/IEC_60335-1.json)
target_link_libraries(PyOpenMagnetics PUBLIC data::insulation_standards)


# The MAS catalogues MKF reads at runtime. cores_stock.ndjson is NOT optional: it is the SMALL one
# (1573 cores vs 18943) and it is what load_cores() reads under settings.useOnlyCoresInStock, the
# default. Without it MKF used to fall back silently to the full cores.ndjson -- ~2.4 GB resident
# after load_all_databases(), and an available-cores advise that grew past 16 GB (ABT #1328).
# MKF now refuses that setting when the stock catalogue is missing, so it must be embedded.
cmrc_add_resource_library(data ALIAS data::data NAMESPACE data WHENCE ${MAS_DIR} PREFIX MAS 
    ${MAS_DIR}/data/core_materials.ndjson 
    ${MAS_DIR}/data/core_shapes.ndjson 
    ${MAS_DIR}/data/cores_stock.ndjson 
    ${MAS_DIR}/data/cores.ndjson 
    ${MAS_DIR}/data/bobbins.ndjson 
    ${MAS_DIR}/data/insulation_materials.ndjson 
    ${MAS_DIR}/data/wire_materials.ndjson 
    ${MAS_DIR}/data/wires.ndjson)
target_link_libraries(PyOpenMagnetics PUBLIC data::data)

cmrc_add_resource_library(core_losses_data ALIAS data::core_losses_data NAMESPACE coreLossesData ${MKF_DIR}/src/data/core_losses/ciGSE_coefficients.json)
target_link_libraries(PyOpenMagnetics PUBLIC data::core_losses_data)

# ABT #1177 (MKF WP8): the design-for-manufacturing rule numbers and their sources. MKF opens it
# as "src/data/dfm_rules.json", hence WHENCE the MKF root (as for the insulation standards).
cmrc_add_resource_library(dfm_rules ALIAS data::dfm_rules NAMESPACE dfmData WHENCE ${MKF_DIR}/ ${MKF_DIR}/src/data/dfm_rules.json)
target_link_libraries(PyOpenMagnetics PUBLIC data::dfm_rules)

include_directories("${CMAKE_BINARY_DIR}/_deps/json-src/include/nlohmann/")
include_directories("${CMAKE_BINARY_DIR}/_deps/pybind11-src/include/")
include_directories("${CMAKE_BINARY_DIR}/_deps/pybind11_json-src/include/pybind11_json/")
include_directories("${CMAKE_BINARY_DIR}/_deps/json-src/include/nlohmann/")
include_directories("${CMAKE_BINARY_DIR}/_deps/magic-enum-src/include")
include_directories("${CMAKE_BINARY_DIR}/_deps/svg-src/src")
include_directories("${CMAKE_BINARY_DIR}/_deps/spline-src/src")
include_directories("${CMAKE_BINARY_DIR}/_deps/json-src/include/")
include_directories("${MKF_DIR}/src/")
include_directories("${MKF_DIR}/src/advisers/")
include_directories("${MKF_DIR}/src/constructive_models/")
include_directories("${MKF_DIR}/src/converter_models/")
include_directories("${MKF_DIR}/src/physical_models/")
include_directories("${MKF_DIR}/src/processors/")
include_directories("${MKF_DIR}/src/support/")
include_directories("${CMAKE_BINARY_DIR}/_deps/eigen-src")
include_directories("${CMAKE_BINARY_DIR}/_cmrc/include")
include_directories("${MAS_DIRECTORY}")
include_directories("src/")

# Kirchhoff: the externalised converter-model library that replaced MKF's converter_models. converter.cpp
# and cmc.cpp are thin shims over its Kirchhoff::api string/JSON facade (libKirchhoffApi.so), and MKF's
# converter_models/KirchhoffBridge.cpp links it too. Built ISOLATED via ExternalProject so Kirchhoff's own
# `namespace MAS` types stay hidden inside the .so and never collide with MKF's identically-named ones —
# only JSON strings cross the boundary. Mirrors MKF/CMakeLists.txt's MKF_USE_KIRCHHOFF wiring.
#   * Default: clone from GitHub at KIRCHHOFF_GIT_TAG (recursive submodules).
#   * Local dev: -DKIRCHHOFF_SOURCE_DIR=/path/to/Kirchhoff to build a working tree instead.
include(ExternalProject)
set(KIRCHHOFF_GIT_TAG "main" CACHE STRING "Kirchhoff git tag/branch to build (when fetching from GitHub)")
set(KIRCHHOFF_SOURCE_DIR "" CACHE PATH "Local Kirchhoff working tree (leave empty to fetch from GitHub)")
set(KIRCHHOFF_BUILD_DIR "${CMAKE_BINARY_DIR}/kirchhoff-build")
# Platform-specific shared-lib artifact names. On Windows a shared library links against an
# import library (.lib, IMPORTED_IMPLIB) with the .dll as the runtime (IMPORTED_LOCATION);
# Linux/macOS link the .so/.dylib directly.
if(WIN32)
    # The Visual Studio generator is multi-config: it emits build artifacts into a per-config
    # subdirectory (Release/), so the KirchhoffApi DLL + import lib land in kirchhoff-build/Release/,
    # NOT kirchhoff-build/ directly. The wheel build is always Release (CMAKE_BUILD_TYPE=Release and
    # the ExternalProject BUILD_COMMAND uses --config Release), so point at that subdir; otherwise the
    # extension link fails with LNK1181: cannot open input file 'KirchhoffApi.lib'.
    set(KIRCHHOFF_API_LIB "${KIRCHHOFF_BUILD_DIR}/Release/KirchhoffApi.dll")
    set(KIRCHHOFF_API_IMPLIB "${KIRCHHOFF_BUILD_DIR}/Release/KirchhoffApi.lib")
elseif(APPLE)
    set(KIRCHHOFF_API_LIB "${KIRCHHOFF_BUILD_DIR}/libKirchhoffApi.dylib")
else()
    set(KIRCHHOFF_API_LIB "${KIRCHHOFF_BUILD_DIR}/libKirchhoffApi.so")
endif()
if(KIRCHHOFF_SOURCE_DIR)
    set(_kirchhoff_src SOURCE_DIR "${KIRCHHOFF_SOURCE_DIR}")
    set(_kirchhoff_hdr_dir "${KIRCHHOFF_SOURCE_DIR}/src")
else()
    # HTTPS (not SSH): the manylinux wheel containers have no ssh binary. Kirchhoff and its PSMA
    # submodules are public, so anonymous HTTPS clones them fine. The submodule URLs in Kirchhoff's
    # own .gitmodules are SSH, so CI additionally sets url."https://github.com/".insteadOf in
    # CIBW_BEFORE_ALL (publish.yml) to rewrite those during the recursive clone.
    set(_kirchhoff_src GIT_REPOSITORY "https://github.com/OpenConverters/Kirchhoff.git"
                       GIT_TAG "${KIRCHHOFF_GIT_TAG}")
    set(_kirchhoff_hdr_dir "${CMAKE_BINARY_DIR}/kirchhoff-ext-prefix/src/kirchhoff_ext/src")
endif()
# Kelvin — KH's shared TAS component selector. Since ~mid-2026 KH requires it
# (add_subdirectory(KELVIN_DIR)) but it is NOT a KH submodule, so the source must be
# supplied or KH fails to configure ("../Kelvin is not an existing directory"). KH
# builds it in-tree reusing its own PEAS, so only the checkout is needed. Mirrors
# MKF/CMakeLists.txt's KIRCHHOFF_KELVIN_DIR wiring. HTTPS for the same manylinux
# reason as the Kirchhoff clone above.
set(KIRCHHOFF_KELVIN_DIR "" CACHE PATH "Local Kelvin checkout for the Kirchhoff build (empty = fetch)")
if(NOT KIRCHHOFF_KELVIN_DIR)
    set(KIRCHHOFF_KELVIN_GIT_TAG "main" CACHE STRING "Kelvin git tag/branch (when fetched for Kirchhoff)")
    FetchContent_Declare(kirchhoff_kelvin
        GIT_REPOSITORY "https://github.com/OpenConverters/Kelvin.git"
        GIT_TAG "${KIRCHHOFF_KELVIN_GIT_TAG}"
        GIT_SUBMODULES ""   # KH overrides KELVIN_PEAS_DIR to its own PEAS; Kelvin's own submodules are unused
        SOURCE_DIR "${CMAKE_BINARY_DIR}/kirchhoff-kelvin-src")
    # Download only — KH does the add_subdirectory(KELVIN_DIR) in its own context.
    FetchContent_GetProperties(kirchhoff_kelvin)
    if(NOT kirchhoff_kelvin_POPULATED)
        FetchContent_Populate(kirchhoff_kelvin)
    endif()
    set(KIRCHHOFF_KELVIN_DIR "${kirchhoff_kelvin_SOURCE_DIR}")
endif()
# The wheels carry no simulator, as none has so far (their ngspice calls throw "built without libngspice"): Kirchhoff's
# bundled ngspice builds on Linux and, with MSYS2, on Windows, not on macOS, and this package does not ship its library.
option(PYOM_ENABLE_NGSPICE "Build Kirchhoff with its bundled ngspice (a local build: the wheel does not ship the library)" OFF)
ExternalProject_Add(kirchhoff_ext
    ${_kirchhoff_src}
    PREFIX "${CMAKE_BINARY_DIR}/kirchhoff-ext-prefix"
    BINARY_DIR "${KIRCHHOFF_BUILD_DIR}"
    CMAKE_ARGS
        -DCMAKE_BUILD_TYPE=Release
        -DKIRCHHOFF_BUILD_SHARED_API=ON   # emit libKirchhoffApi.so (string facade, hidden internals)
        -DKIRCHHOFF_BUILD_PYBIND=OFF
        -DENABLE_NGSPICE=${PYOM_ENABLE_NGSPICE}
        -DMKF_DIR=${MKF_DIR}              # this MKF supplies the shared WaveformProcessor, not the older commit Kirchhoff pins
        -DKELVIN_DIR=${KIRCHHOFF_KELVIN_DIR}  # Kelvin source (fetched above or a local checkout)
    # Build ONLY the KirchhoffApi shared lib (+ its dependency chain), not Kirchhoff's standalone
    # test/example executables. The wheel needs only the facade lib, and those demos/tests use POSIX
    # popen/pclose (MSVC-only _popen/_pclose) that break the Windows build — and compiling 25+ binaries
    # per Python version is pure waste. src/ (the library) is clean of popen.
    BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --config Release --target KirchhoffApi
    BUILD_ALWAYS OFF
    INSTALL_COMMAND ""
    BUILD_BYPRODUCTS "${KIRCHHOFF_API_LIB}" "${KIRCHHOFF_API_IMPLIB}")
include_directories("${_kirchhoff_hdr_dir}")
add_library(KirchhoffApi SHARED IMPORTED)
set_target_properties(KirchhoffApi PROPERTIES IMPORTED_LOCATION "${KIRCHHOFF_API_LIB}")
if(WIN32)
    set_target_properties(KirchhoffApi PROPERTIES IMPORTED_IMPLIB "${KIRCHHOFF_API_IMPLIB}")
endif()
add_dependencies(KirchhoffApi kirchhoff_ext)
target_link_libraries(PyOpenMagnetics PRIVATE KirchhoffApi)
add_dependencies(PyOpenMagnetics kirchhoff_ext)

# Ship libKirchhoffApi next to the extension in the wheel and point the extension's RPATH at
# itself, so (1) the co-built shared lib resolves at runtime and (2) the wheel-repair tools
# (auditwheel / delocate / delvewheel) can LOCATE and vendor it — otherwise auditwheel fails with
# "required library libKirchhoffApi.so could not be located" even though the build linked fine.
if(APPLE)
    set_target_properties(PyOpenMagnetics PROPERTIES INSTALL_RPATH "@loader_path" BUILD_WITH_INSTALL_RPATH TRUE)
elseif(NOT WIN32)
    set_target_properties(PyOpenMagnetics PROPERTIES INSTALL_RPATH "$ORIGIN" BUILD_WITH_INSTALL_RPATH TRUE)
endif()
install(FILES "${KIRCHHOFF_API_LIB}" DESTINATION .)

# target_link_libraries(PyOpenMagnetics PUBLIC MKF)



install(TARGETS PyOpenMagnetics LIBRARY DESTINATION .)

# Install the package __init__.py so `import PyOpenMagnetics` exposes the
# compiled extension's API. Without it the wheel installs as an empty PEP-420
# namespace package and `PyOpenMagnetics.<fn>` resolves to nothing. It lives in
# _packaging/ (not the repo root) so the repo checkout cannot shadow the installed
# package when pytest runs from the repo root (ABT #597). The leading underscore
# matters: a directory literally named "packaging" shadows the REAL `packaging`
# PyPI library that build backends and pytest import, breaking `python -m build`
# and pytest with "No module named packaging.PyOpenMagnetics".
install(FILES _packaging/__init__.py DESTINATION .)
# Engine-commit provenance, configured above from the resolved MKF/MAS heads.
install(FILES "${CMAKE_BINARY_DIR}/_build_info.py" DESTINATION .)

# Install documentation files for AI assistants
install(FILES AGENTS.md llms.txt PyOpenMagnetics.pyi DESTINATION .)