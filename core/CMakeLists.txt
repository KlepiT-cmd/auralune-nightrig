add_library(nightrig_core STATIC
    src/Analysis.cpp
    src/Biquad.cpp
    src/Convolver.cpp
    src/FFT.cpp
    src/OutputStage.cpp
    src/Oversampler.cpp
    src/Parameters.cpp
    src/RcNetwork.cpp
    src/State.cpp
    src/ZeroLatencyConvolver.cpp)
target_include_directories(nightrig_core PUBLIC include)
target_compile_features(nightrig_core PUBLIC cxx_std_20)
set_target_properties(nightrig_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
nightrig_set_warnings(nightrig_core)
