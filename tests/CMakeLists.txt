include(GoogleTest)

add_executable(test_crystal test_crystal.cxx)
target_link_libraries(test_crystal GTest::gtest_main dx2 Eigen3::Eigen nlohmann_json::nlohmann_json gemmi::gemmi_cpp)

add_executable(test_scan test_scan.cxx)
target_link_libraries(test_scan GTest::gtest_main dx2 nlohmann_json::nlohmann_json)

add_executable(test_profile test_profile.cxx)
target_link_libraries(test_profile GTest::gtest_main dx2 nlohmann_json::nlohmann_json)

add_executable(test_profile_ops test_profile_ops.cxx)
target_link_libraries(test_profile_ops GTest::gtest_main dx2 nlohmann_json::nlohmann_json)

add_executable(test_beam test_beam.cxx)
target_link_libraries(test_beam GTest::gtest_main dx2 Eigen3::Eigen nlohmann_json::nlohmann_json)

add_executable(test_beam_ops test_beam_ops.cxx)
target_link_libraries(test_beam_ops GTest::gtest_main dx2 Eigen3::Eigen nlohmann_json::nlohmann_json)

add_executable(test_detector_attenuations test_detector_attenuations.cxx)
target_link_libraries(test_detector_attenuations GTest::gtest_main dx2)

add_executable(test_goniometer test_goniometer.cxx)
target_link_libraries(test_goniometer GTest::gtest_main dx2 nlohmann_json::nlohmann_json)

add_executable(test_h5dispatch test_h5dispatch.cxx)
target_link_libraries(test_h5dispatch GTest::gtest_main dx2 hdf5::hdf5)

add_executable(test_write_h5_array test_write_h5_array.cxx)
target_link_libraries(test_write_h5_array GTest::gtest_main dx2 hdf5::hdf5)

add_compile_definitions(
    TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/tests/data"
) # Test data dir used in the two tests below.

add_executable(test_read_h5_array test_read_h5_array.cxx)
target_link_libraries(test_read_h5_array GTest::gtest_main dx2 hdf5::hdf5)

add_executable(test_reflection_table test_reflection_table.cxx)
target_link_libraries(test_reflection_table GTest::gtest_main dx2)

add_executable(test_pixel_type test_pixel_type.cxx)
target_link_libraries(test_pixel_type GTest::gtest_main dx2 hdf5::hdf5)

add_executable(test_frame test_frame.cxx)
target_link_libraries(test_frame GTest::gtest_main dx2)

add_executable(test_chunk_decoder test_chunk_decoder.cxx)
target_link_libraries(test_chunk_decoder GTest::gtest_main dx2 hdf5::hdf5)

add_executable(test_h5_image_source test_h5_image_source.cxx)
target_link_libraries(test_h5_image_source GTest::gtest_main dx2 hdf5::hdf5)

add_executable(test_frame_prefetcher test_frame_prefetcher.cxx)
target_link_libraries(test_frame_prefetcher GTest::gtest_main dx2 hdf5::hdf5)

add_executable(test_nxmx test_nxmx.cxx)
target_link_libraries(test_nxmx GTest::gtest_main dx2 hdf5::hdf5)

add_executable(test_h5link test_h5link.cxx)
target_link_libraries(test_h5link GTest::gtest_main dx2 hdf5::hdf5)

add_executable(test_experiment test_experiment.cxx)
target_link_libraries(test_experiment GTest::gtest_main dx2)

add_executable(test_experiment_list test_experiment_list.cxx)
target_link_libraries(test_experiment_list GTest::gtest_main dx2)

set(DX2_TESTS
    test_crystal
    test_beam
    test_profile
    test_profile_ops
    test_scan
    test_beam_ops
    test_detector_attenuations
    test_goniometer
    test_h5dispatch
    test_write_h5_array
    test_read_h5_array
    test_reflection_table
    test_pixel_type
    test_frame
    test_chunk_decoder
    test_h5_image_source
    test_frame_prefetcher
    test_nxmx
    test_h5link
    test_experiment
    test_experiment_list
)

# Tests that open the same HDF5 files on disk. HDF5 locks a file opened for
# writing and fails rather than waits on contention, so these must not run
# concurrently under ctest -j.
set(DX2_HDF5_FILE_TESTS
    test_write_h5_array
    test_read_h5_array
    test_reflection_table
    test_h5_image_source
    test_frame_prefetcher
    test_nxmx
    test_h5link
)

foreach(t ${DX2_TESTS})
    set(props LABELS dx2tests)
    if(t IN_LIST DX2_HDF5_FILE_TESTS)
        list(APPEND props RESOURCE_LOCK dx2_hdf5_files)
    endif()
    gtest_discover_tests(${t} PROPERTIES ${props})
endforeach()
