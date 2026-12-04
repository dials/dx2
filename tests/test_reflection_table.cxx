#include <dx2/reflection.hpp>
#include <filesystem>
#include <fmt/core.h>
#include <gtest/gtest.h>
#include <iostream>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/*
 * Test fixture for ReflectionTable tests. This fixture sets up the test
 * environment for the ReflectionTable class and provides a common path
 * to the test file.
 */
class ReflectionTableTest : public ::testing::Test {
protected:
  std::filesystem::path test_file_path;
  std::vector<std::filesystem::path> temp_files;

  void SetUp() override {
    test_file_path = std::filesystem::path(TEST_DATA_DIR) / "cut_strong.refl";
  }

  // Runs even when an ASSERT_* has returned early from the test body.
  void TearDown() override {
    for (const auto &path : temp_files) {
      std::filesystem::remove(path);
    }
  }

  // Returns a scratch path in the working directory, removed in TearDown.
  std::filesystem::path temp_path(const std::string &name) {
    return temp_files.emplace_back(std::filesystem::current_path() / name);
  }
};

#pragma region Loading
TEST_F(ReflectionTableTest, LoadsAllColumns) {
  ReflectionTable table(test_file_path.string());

  auto names = table.get_column_names();
  std::cout << "Loaded column names:\n";
  for (const auto &name : names) {
    std::cout << "  - " << name << "\n";
  }

  EXPECT_FALSE(names.empty());
  EXPECT_NE(std::find(names.begin(), names.end(), "xyzobs.px.value"),
            names.end());
}

TEST_F(ReflectionTableTest, TryGetColumnSucceedsOnCorrectType) {
  ReflectionTable table(test_file_path.string());

  auto px = table.column<double>("xyzobs.px.value");
  ASSERT_TRUE(px.has_value());

  const auto &span = px.value();
  std::cout << "xyzobs.px.value shape: " << span.extent(0) << "x"
            << span.extent(1) << "\n";
  EXPECT_EQ(span.extent(1), 3);
  EXPECT_GT(span.extent(0), 0);
}

TEST_F(ReflectionTableTest, TryGetColumnFailsOnWrongType) {
  ReflectionTable table(test_file_path.string());

  auto col = table.column<int>("xyzobs.px.value");
  std::cout << "Column retrieval (int): "
            << (col.has_value() ? "found" : "not found") << "\n";
  EXPECT_FALSE(col.has_value());
}

TEST_F(ReflectionTableTest, ConstructorWithIDsStoresMetadataCorrectly) {
  std::vector<uint64_t> ids = {123, 456};
  std::vector<std::string> labels = {"foo", "bar"};

  ReflectionTable table(ids, labels);

  EXPECT_EQ(table.get_experiment_ids(), ids);
  EXPECT_EQ(table.get_identifiers(), labels);
}
#pragma endregion

#pragma region Validation
TEST_F(ReflectionTableTest, AllDatasetsLoadSuccessfully) {
  ReflectionTable table(test_file_path.string());

  std::vector<std::string> expected = get_datasets_in_group(
      test_file_path.string(), "/dials/processing/group_0");

  std::vector<std::string> loaded = table.get_column_names();

  for (const std::string &full_dataset_path : expected) {
    std::string name = get_dataset_name(full_dataset_path);

    // Make sure it's present
    auto it = std::find(loaded.begin(), loaded.end(), name);
    EXPECT_NE(it, loaded.end()) << "Dataset not loaded: " << name;

    if (it != loaded.end()) {
      std::cout << "✅ Dataset loaded: " << name << "\n";
    } else {
      std::cerr << "❌ Dataset missing: " << name << "\n";
    }
  }
}

TEST_F(ReflectionTableTest, GenerateNewAttributesAppendsCorrectly) {
  ReflectionTable table;
  auto initial_ids = table.get_experiment_ids().size();
  auto initial_labels = table.get_identifiers().size();

  auto [new_id, new_label] = table.generate_new_attributes();

  EXPECT_EQ(table.get_experiment_ids().size(), initial_ids + 1);
  EXPECT_EQ(table.get_identifiers().size(), initial_labels + 1);
  EXPECT_EQ(table.get_experiment_ids().back(), new_id);
  EXPECT_EQ(table.get_identifiers().back(), new_label);
  EXPECT_FALSE(new_label.empty());
}

TEST_F(ReflectionTableTest, GenerateMultipleAttributes_UniqueUUIDs) {
  ReflectionTable table;

  constexpr size_t num_to_generate = 10;
  std::unordered_set<std::string> uuids;

  for (size_t i = 0; i < num_to_generate; ++i) {
    auto [id, uuid] = table.generate_new_attributes();

    EXPECT_FALSE(uuid.empty()) << "UUID is empty at index " << i;

    // Insert returns false if duplicate
    bool inserted = uuids.insert(uuid).second;
    EXPECT_TRUE(inserted) << "Duplicate UUID generated: " << uuid;
  }

  EXPECT_EQ(uuids.size(), num_to_generate) << "Expected all UUIDs to be unique";

  std::cout << "✅ Generated " << num_to_generate << " unique UUIDs.\n";
}

TEST_F(ReflectionTableTest, GenerateMultipleAttributes_MonotonicExperimentIDs) {
  ReflectionTable table;

  constexpr size_t num_to_generate = 10;
  std::vector<uint64_t> ids;

  for (size_t i = 0; i < num_to_generate; ++i) {
    auto [id, uuid] = table.generate_new_attributes();
    ids.push_back(id);
  }

  for (size_t i = 1; i < ids.size(); ++i) {
    EXPECT_LT(ids[i - 1], ids[i])
        << "Experiment IDs not strictly increasing between index " << i - 1
        << " and " << i << ": " << ids[i - 1] << " vs " << ids[i];
  }

  std::cout << "✅ Generated " << num_to_generate
            << " monotonically increasing experiment IDs.\n";
}
#pragma endregion

#pragma region Access
TEST_F(ReflectionTableTest, AccessNonExistentColumn) {
  ReflectionTable table(test_file_path.string());

  // Attempt to access a column that does not exist
  auto non_existent_column = table.column<double>("non_existent_column");

  /**
   * Attemtping to access a non-existent column should return an empty
   * optional.
   *
   * This is a test to ensure that the column retrieval mechanism
   * correctly handles cases where the requested column does not exist.
   */

  std::cout << "Attempting to access non-existent column: "
            << (non_existent_column.has_value() ? "found" : "not found")
            << "\n";

  // Ensure the column retrieval fails
  EXPECT_FALSE(non_existent_column.has_value());
}
#pragma endregion

#pragma region Size
TEST_F(ReflectionTableTest, SizeOfEmptyTableIsZero) {
  ReflectionTable table;
  EXPECT_EQ(table.size(), 0u);
}

TEST_F(ReflectionTableTest, SizeMatchesAddedColumnRowCount) {
  ReflectionTable table;
  std::vector<double> data{1.0, 2.0, 3.0, 4.0};
  table.add_column("col", data);
  EXPECT_EQ(table.size(), 4u);
}

TEST_F(ReflectionTableTest, SizeMatchesLoadedColumnExtent) {
  ReflectionTable table(test_file_path.string());

  auto col = table.column<double>("xyzobs.px.value");
  ASSERT_TRUE(col.has_value());

  EXPECT_EQ(table.size(), col->extent(0));
  EXPECT_GT(table.size(), 0u);
}
#pragma endregion

#pragma region Adding
TEST_F(ReflectionTableTest, AddColumn1D) {
  ReflectionTable table;
  std::vector<double> data{1.0, 2.0, 3.0};
  table.add_column("col_1d", data); // 1D: implicit shape [3]

  auto col = table.column<double>("col_1d");
  ASSERT_TRUE(col.has_value());

  std::cout << "[AddColumn1D] Shape: " << col->extent(0) << "x"
            << col->extent(1) << "\n";
  for (size_t i = 0; i < col->extent(0); ++i) {
    std::cout << "  col(" << i << ", 0) = " << (*col)[i, 0] << "\n";
  }
}

TEST_F(ReflectionTableTest, AddColumn2D) {
  ReflectionTable table;
  std::vector<double> data{1.1, 1.2, 2.1, 2.2, 3.1, 3.2}; // 2D: shape [3, 2]
  table.add_column("col_2d", 3, 2, data);

  auto col = table.column<double>("col_2d");
  ASSERT_TRUE(col.has_value());

  std::cout << "[AddColumn2D] Shape: " << col->extent(0) << "x"
            << col->extent(1) << "\n";
  for (size_t i = 0; i < col->extent(0); ++i) {
    for (size_t j = 0; j < col->extent(1); ++j) {
      std::cout << "  col(" << i << ", " << j << ") = " << (*col)[i, j] << "\n";
    }
  }
}

TEST_F(ReflectionTableTest, AddColumnExplicit) {
  ReflectionTable table;

  // 2D shape explicitly specified as {3, 3}
  std::vector<double> data{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0};
  table.add_column("col_explicit", std::vector<size_t>{3, 3}, data);

  auto col = table.column<double>("col_explicit");
  ASSERT_TRUE(col.has_value());

  std::cout << "[AddColumnExplicit] Shape: " << col->extent(0) << "x"
            << col->extent(1) << "\n";
  for (size_t i = 0; i < col->extent(0); ++i) {
    for (size_t j = 0; j < col->extent(1); ++j) {
      std::cout << "  col(" << i << ", " << j << ") = " << (*col)[i, j] << "\n";
    }
  }

  // Basic value check
  EXPECT_DOUBLE_EQ(((*col)[1, 1]), 5.0);
  EXPECT_DOUBLE_EQ(((*col)[2, 2]), 9.0);
}

TEST_F(ReflectionTableTest, AddColumnRejectsAShapeWithThreeEntries) {
  ReflectionTable table;

  // Invalid shape {2, 2, 3}: neither {N} nor {N, M}
  std::vector<double> data(12);
  std::iota(data.begin(), data.end(), 0.0);

  try {
    table.add_column("col_3d", std::vector<size_t>{2, 2, 3}, data);
    FAIL() << "Expected std::runtime_error";
  } catch (const std::runtime_error &e) {
    std::cout << "[AddColumnRejectsAShapeWithThreeEntries] Caught error: "
              << e.what() << "\n";
    EXPECT_TRUE(std::string(e.what()).find("must be {N} or {N, M}") !=
                std::string::npos)
        << "Error message does not name the supported shapes";
  } catch (...) {
    FAIL() << "Expected std::runtime_error: shape must be {N} or {N, M}";
  }
}

TEST_F(ReflectionTableTest, AddColumnRejectsMismatchedRowCount) {
  ReflectionTable table;

  // First column: 3 rows
  table.add_column("col1", std::vector<double>{1.0, 2.0, 3.0});

  // Second column: 2 rows – should throw
  std::vector<double> bad_data{4.0, 5.0};
  try {
    table.add_column("col2", bad_data);
    FAIL() << "Expected std::runtime_error due to row count mismatch";
  } catch (const std::runtime_error &e) {
    std::cout << "[AddColumnRejectsMismatchedRowCount] Caught error: "
              << e.what() << "\n";
    EXPECT_TRUE(std::string(e.what()).find("Row count mismatch") !=
                std::string::npos);
  } catch (...) {
    FAIL() << "Expected std::runtime_error: row count mismatch";
  }
}

TEST_F(ReflectionTableTest, AddDuplicateColumnThrows) {
  ReflectionTable table;
  std::vector<double> data{1.0, 2.0, 3.0};
  table.add_column("dup", data);

  try {
    table.add_column("dup", data); // Add column with same name again
    FAIL() << "Expected logic_error or appropriate overwrite warning";
  } catch (const std::exception &e) {
    std::cout << "[AddDuplicateColumnThrows] Caught: " << e.what() << "\n";
    EXPECT_TRUE(std::string(e.what()).find("already exists") !=
                std::string::npos);
  }
}

TEST_F(ReflectionTableTest, UpdateColumnReplacesData) {
  ReflectionTable table;
  table.add_column("col", std::vector<double>{1.0, 2.0, 3.0});

  table.update_column("col", std::vector<double>{4.0, 5.0, 6.0});

  auto col = table.column<double>("col");
  ASSERT_TRUE(col.has_value());
  ASSERT_EQ(col->extent(0), 3);
  EXPECT_DOUBLE_EQ(((*col)[0, 0]), 4.0);
  EXPECT_DOUBLE_EQ(((*col)[1, 0]), 5.0);
  EXPECT_DOUBLE_EQ(((*col)[2, 0]), 6.0);
}

TEST_F(ReflectionTableTest, UpdateColumnThrowsIfMissing) {
  ReflectionTable table;
  table.add_column("col", std::vector<double>{1.0, 2.0, 3.0});

  try {
    table.update_column("missing", std::vector<double>{4.0, 5.0, 6.0});
    FAIL() << "Expected std::runtime_error for missing column";
  } catch (const std::runtime_error &e) {
    std::cout << "[UpdateColumnThrowsIfMissing] Caught: " << e.what() << "\n";
    EXPECT_TRUE(std::string(e.what()).find("not found") != std::string::npos);
  } catch (...) {
    FAIL() << "Expected std::runtime_error: column not found";
  }
}

TEST_F(ReflectionTableTest, UpdateColumnRejectsMismatchedRowCount) {
  ReflectionTable table;
  table.add_column("a", std::vector<double>{1.0, 2.0, 3.0});
  table.add_column("b", std::vector<double>{4.0, 5.0, 6.0});

  try {
    // 4 rows where the rest of the table has 3 - should throw
    table.update_column("b", std::vector<double>{7.0, 8.0, 9.0, 10.0});
    FAIL() << "Expected std::runtime_error due to row count mismatch";
  } catch (const std::runtime_error &e) {
    std::cout << "[UpdateColumnRejectsMismatchedRowCount] Caught: " << e.what()
              << "\n";
    EXPECT_TRUE(std::string(e.what()).find("Row count mismatch") !=
                std::string::npos);
  } catch (...) {
    FAIL() << "Expected std::runtime_error: row count mismatch";
  }
}

TEST_F(ReflectionTableTest, UpdateColumnPreservesOrder) {
  ReflectionTable table;
  table.add_column("a", std::vector<double>{1.0, 2.0});
  table.add_column("b", std::vector<double>{3.0, 4.0});
  table.add_column("c", std::vector<double>{5.0, 6.0});

  table.update_column("b", std::vector<double>{30.0, 40.0});

  auto names = table.get_column_names();
  ASSERT_EQ(names.size(), 3u);
  EXPECT_EQ(names[0], "a");
  EXPECT_EQ(names[1], "b");
  EXPECT_EQ(names[2], "c");
}

// A column type outside h5dispatch::ColumnTypes is a compile error in
// add_column, update_column and column<T>, so it can only be checked here.
namespace {
struct UnsupportedColumnType {
  int x;
};
} // namespace
static_assert(!h5dispatch::is_column_type_v<UnsupportedColumnType>,
              "An arbitrary struct must not be a column type");
static_assert(!h5dispatch::is_column_type_v<bool>,
              "bool must be stored as BoolEnum, not as a column type");
static_assert(std::is_same_v<decltype(std::declval<ReflectionTable &>()
                                          .column<double>("")),
                             std::optional<mdspan_type<double>>>,
              "A mutable table must give a writable column view");
static_assert(std::is_same_v<decltype(std::declval<const ReflectionTable &>()
                                          .column<double>("")),
                             std::optional<mdspan_type<const double>>>,
              "A const table must give a read-only column view");

TEST_F(ReflectionTableTest, CopiedTableOwnsItsColumnData) {
  ReflectionTable original;
  original.add_column("x", std::vector<double>{1.0, 2.0, 3.0});

  ReflectionTable copy = original;
  copy.column<double>("x").value()[0, 0] = 42.0;

  EXPECT_EQ((original.column<double>("x").value()[0, 0]), 1.0)
      << "Writing through the copy changed the original";
  EXPECT_EQ((copy.column<double>("x").value()[0, 0]), 42.0)
      << "Write through the copy's view was lost";
}

TEST_F(ReflectionTableTest, ColumnViewStaysValidAfterMoreColumnsAreAdded) {
  ReflectionTable table;
  table.add_column("first", std::vector<int>{1, 2, 3});
  auto view = table.column<int>("first").value();

  // Enough columns to force the column vector to reallocate.
  for (int i = 0; i < 64; ++i) {
    table.add_column("extra_" + std::to_string(i), std::vector<int>{i, i, i});
  }

  for (size_t i = 0; i < 3; ++i) {
    EXPECT_EQ((view[i, 0]), static_cast<int>(i) + 1)
        << "View taken before reallocation reads wrong data at row " << i;
  }
}

TEST_F(ReflectionTableTest, WriteTableFromScratchAndReload) {
  // Construct a table from scratch
  ReflectionTable table;

  // Add an integer column
  std::vector<int> example_data{0, 2, 3, 1};
  std::string column_name = "id";
  table.add_column<int>(column_name, 4, 1, example_data);

  // Add metadata
  std::vector<uint64_t> experiment_ids{101, 202};
  std::vector<std::string> identifiers{"alpha", "beta"};
  table.set_experiment_ids(experiment_ids);
  table.set_identifiers(identifiers);

  // Write to a temporary file
  std::filesystem::path temp_file =
      temp_path("reflection_test_scratch_write.h5");
  table.write(temp_file.string());

  // Reload from file
  ReflectionTable loaded(temp_file.string());

  // Validate column presence and contents
  auto span = loaded.column<int>("id");
  ASSERT_TRUE(span.has_value());
  ASSERT_EQ(span->extent(0), 4);
  ASSERT_EQ(span->extent(1), 1);
  for (size_t i = 0; i < 4; ++i) {
    EXPECT_EQ(((*span)[i, 0]), example_data[i]);
  }

  // Validate metadata round-trip
  const auto &reloaded_ids = loaded.get_experiment_ids();
  const auto &reloaded_identifiers = loaded.get_identifiers();

  ASSERT_EQ(reloaded_ids.size(), experiment_ids.size());
  ASSERT_EQ(reloaded_identifiers.size(), identifiers.size());

  for (size_t i = 0; i < experiment_ids.size(); ++i) {
    EXPECT_EQ(reloaded_ids[i], experiment_ids[i]);
    EXPECT_EQ(reloaded_identifiers[i], identifiers[i]);
  }
}

TEST_F(ReflectionTableTest, WritesExperimentMetadataLargerThan64KiB) {
  // 25600 experiments pushes both metadata attributes past 64 KiB
  constexpr size_t n_experiments = 25600;

  ReflectionTable table;
  table.add_column<int>("id", std::vector<int>{0, 1, 2});

  std::vector<uint64_t> experiment_ids(n_experiments);
  std::vector<std::string> identifiers(n_experiments);
  for (size_t i = 0; i < n_experiments; ++i) {
    experiment_ids[i] = i;
    identifiers[i] = fmt::format("{:08x}-0000-4000-8000-000000000000", i);
  }
  table.set_experiment_ids(experiment_ids);
  table.set_identifiers(identifiers);

  std::filesystem::path temp_file =
      temp_path("reflection_test_large_metadata.h5");
  table.write(temp_file.string());

  ReflectionTable loaded(temp_file.string());
  EXPECT_EQ(loaded.get_experiment_ids(), experiment_ids)
      << "experiment_ids did not round-trip for " << n_experiments
      << " experiments";
  EXPECT_EQ(loaded.get_identifiers(), identifiers)
      << "identifiers did not round-trip for " << n_experiments
      << " experiments";
}

TEST_F(ReflectionTableTest, WriteOverwritesExistingFile) {
  std::filesystem::path temp_file = temp_path("reflection_test_overwrite.h5");

  // First write: a table with two columns ("id" and "extra")
  {
    ReflectionTable first;
    first.add_column<int>("id", std::vector<int>{1, 2, 3});
    first.add_column<int>("extra", std::vector<int>{10, 20, 30});
    first.write(temp_file.string());
  }

  // Second write to the SAME path: a different table with only "id"
  {
    ReflectionTable second;
    second.add_column<int>("id", std::vector<int>{7, 8});
    second.write(temp_file.string());
  }

  // Reload and confirm the file reflects only the second table (overwrite,
  // not update): "extra" should be gone and "id" should match the second write.
  ReflectionTable loaded(temp_file.string());

  auto extra = loaded.column<int>("extra");
  EXPECT_FALSE(extra.has_value())
      << "Stale 'extra' column survived - write did not overwrite the file";

  auto id = loaded.column<int>("id");
  ASSERT_TRUE(id.has_value());
  ASSERT_EQ(id->extent(0), 2);
  EXPECT_EQ(((*id)[0, 0]), 7);
  EXPECT_EQ(((*id)[1, 0]), 8);
}

TEST_F(ReflectionTableTest, AddBooleanColumnFromVectorBool) {
  ReflectionTable table;

  std::vector<bool> bool_data = {true, false, true, true, false};
  table.add_column("bools", bool_data);

  // Try both forms:
  auto col_bool = table.column<ReflectionTable::BoolEnum>("bools");
  ASSERT_TRUE(col_bool.has_value());

  for (size_t i = 0; i < bool_data.size(); ++i) {
    bool expected = bool_data[i];
    /* BoolEnum is stored in the HDF5 file as an 8-bit enum, not raw
     * uint8_t. So we must query using the enum type, not uint8_t or
     * bool.
     */
    bool actual = col_bool.value()[i, 0] == ReflectionTable::BoolEnum::TRUE;
    std::cout << "Row " << i << ": expected " << expected << ", got " << actual
              << "\n";
    EXPECT_EQ(actual, expected) << "Mismatch at index " << i << ": expected "
                                << expected << ", got " << actual;
  }
}

TEST_F(ReflectionTableTest, WriteBooleanColumnTwiceInOneProcess) {
  const std::vector<bool> bool_data = {true, false, true, true, false};
  const std::vector<std::filesystem::path> paths = {
      temp_path("reflection_test_bool_first.h5"),
      temp_path("reflection_test_bool_second.h5")};

  for (const auto &temp_file : paths) {
    ReflectionTable table;
    table.add_column("bools", bool_data);
    table.write(temp_file.string());
  }

  for (const auto &temp_file : paths) {
    ReflectionTable loaded(temp_file.string());
    auto col_bool = loaded.column<ReflectionTable::BoolEnum>("bools");
    ASSERT_TRUE(col_bool.has_value())
        << "Boolean column missing from " << temp_file;
    ASSERT_EQ(col_bool->extent(0), bool_data.size())
        << "Row count mismatch in " << temp_file;
    for (size_t i = 0; i < bool_data.size(); ++i) {
      bool actual = (*col_bool)[i, 0] == ReflectionTable::BoolEnum::TRUE;
      EXPECT_EQ(actual, bool_data[i])
          << "Mismatch at index " << i << " in " << temp_file;
    }
  }
}
#pragma endregion

#pragma region Selection
TEST_F(ReflectionTableTest, SelectWithMaskReturnsSameResultAsExplicitIndices) {
  ReflectionTable table(test_file_path.string());

  auto px = table.column<double>("xyzobs.px.value");
  ASSERT_TRUE(px);
  const auto &span = px.value();

  std::vector<bool> mask(span.extent(0), false);
  std::vector<size_t> indices;

  for (size_t i = 0; i < span.extent(0); ++i) {
    if (span[i, 2] > 1.0) {
      mask[i] = true;
      indices.push_back(i);
    }
  }

  std::cout << "Mask selected " << indices.size() << " rows\n";

  auto table_from_mask = table.select(mask);
  auto table_from_indices = table.select(indices);

  auto mask_span = table_from_mask.column<double>("xyzobs.px.value").value();
  auto idx_span = table_from_indices.column<double>("xyzobs.px.value").value();

  ASSERT_EQ(mask_span.extent(0), idx_span.extent(0));
  ASSERT_EQ(mask_span.extent(1), idx_span.extent(1));

  for (size_t i = 0; i < std::min<size_t>(mask_span.extent(0), 3); ++i) {
    std::cout << "Row " << i << ": "
              << "mask_z = " << mask_span[i, 2]
              << ", idx_z = " << idx_span[i, 2] << "\n";
  }

  for (size_t i = 0; i < mask_span.extent(0); ++i) {
    for (size_t j = 0; j < mask_span.extent(1); ++j) {
      EXPECT_EQ((mask_span[i, j]), (idx_span[i, j]));
    }
  }
}

TEST_F(ReflectionTableTest, SelectEmptyReturnsEmptyTable) {
  ReflectionTable table(test_file_path.string());
  ReflectionTable empty = table.select(std::vector<size_t>{});

  std::cout << "Selecting with empty row set...\n";
  for (const auto &name : table.get_column_names()) {
    auto span = empty.column<double>(name);
    if (span) {
      std::cout << "  " << name << " has " << span->extent(0) << " rows\n";
      EXPECT_EQ(span.value().extent(0), 0);
    }
  }
}

TEST_F(ReflectionTableTest, SelectSubsetUsingTypedFindRows) {
  ReflectionTable table(test_file_path.string());

  // Define a predicate that selects rows where the z-coordinate (3rd column) is
  // greater than 1.0
  auto selected = table.find_rows(ColumnPredicate<double>{
      "xyzobs.px.value",
      [](const auto &span, size_t i) { return span[i, 2] > 1.0; }});

  std::cout << "Selected " << selected.size() << " rows where z > 1.0\n";
  EXPECT_FALSE(selected.empty());

  // Filter the table to include only the selected rows
  auto filtered = table.select(selected);

  // Extract the filtered xyzobs.px.value column
  auto filtered_px = filtered.column<double>("xyzobs.px.value");
  ASSERT_TRUE(filtered_px);
  const auto &filtered_span = filtered_px.value();

  // Print the first few z-values (i.e. the value at column index 2)
  for (size_t i = 0; i < std::min<size_t>(filtered_span.extent(0), 5); ++i) {
    std::cout << "z[" << i << "] = " << filtered_span[i, 2] << "\n";
  }

  // Validate all selected rows meet the predicate condition
  for (size_t i = 0; i < filtered_span.extent(0); ++i) {
    EXPECT_GT((filtered_span[i, 2]), 1.0);
  }
}

TEST_F(ReflectionTableTest, SelectSubsetWithMultipleTypedPredicates_OR) {
  ReflectionTable table(test_file_path.string());

  // Combine two predicates: x > 200 (column 0) or z < 5.0 (column 2)
  auto selected =
      table.find_rows(logic::LogicalOp::Or,
                      ColumnPredicate<double>{"xyzobs.px.value",
                                              [](const auto &span, size_t i) {
                                                return span[i, 0] > 200.0;
                                              }},
                      ColumnPredicate<double>{"xyzobs.px.value",
                                              [](const auto &span, size_t i) {
                                                return span[i, 2] < 5.0;
                                              }});

  std::cout << "Selected " << selected.size()
            << " rows with x > 200 OR z < 5.0\n";
  EXPECT_FALSE(selected.empty());

  // Select rows from table and extract the column
  auto filtered = table.select(selected);
  auto filtered_px = filtered.column<double>("xyzobs.px.value");
  ASSERT_TRUE(filtered_px);
  const auto &span = filtered_px.value();

  // Verify each selected row satisfies at least one predicate
  for (size_t i = 0; i < span.extent(0); ++i) {
    EXPECT_TRUE((span[i, 0] > 200.0 || span[i, 2] < 5.0));
  }
}

TEST_F(ReflectionTableTest, SelectSubsetWithMultipleTypedPredicates_AND) {
  ReflectionTable table(test_file_path.string());

  // Combine two predicates: x > 200 (column 0) and z < 5.0 (column 2)
  auto selected =
      table.find_rows(logic::LogicalOp::And,
                      ColumnPredicate<double>{"xyzobs.px.value",
                                              [](const auto &span, size_t i) {
                                                return span[i, 0] > 200.0;
                                              }},
                      ColumnPredicate<double>{"xyzobs.px.value",
                                              [](const auto &span, size_t i) {
                                                return span[i, 2] < 5.0;
                                              }});

  std::cout << "Selected " << selected.size()
            << " rows with x > 200 AND z < 5.0\n";
  EXPECT_FALSE(selected.empty());

  // Select and validate all remaining rows satisfy both predicates
  auto filtered = table.select(selected);
  auto filtered_px = filtered.column<double>("xyzobs.px.value");
  ASSERT_TRUE(filtered_px);
  const auto &span = filtered_px.value();

  for (size_t i = 0; i < span.extent(0); ++i) {
    EXPECT_TRUE((span[i, 0] > 200.0 && span[i, 2] < 5.0));
  }
}

TEST_F(ReflectionTableTest, FindRowsThrowsOnWrongType) {
  ReflectionTable table(test_file_path.string());

  try {
    table.find_rows(
        ColumnPredicate<int>{"xyzobs.px.value", [](const auto &span, size_t i) {
                               return span[i, 0] > 0;
                             }});
    FAIL() << "Expected std::runtime_error: type mismatch";
  } catch (const std::runtime_error &e) {
    std::cout << "[FindRowsThrowsOnWrongType] Error: " << e.what() << "\n";
    EXPECT_TRUE(std::string(e.what()).find("wrong type") != std::string::npos);
  }
}
#pragma endregion

#pragma region Writing
TEST_F(ReflectionTableTest, WriteAndReloadProducesSameData) {
  // Load original table
  ReflectionTable table(test_file_path.string());

  // Take a small sample for writing
  std::vector<size_t> selected_rows = {0, 1, 2};
  ReflectionTable subset = table.select(selected_rows);

  // Temporary write path
  std::filesystem::path temp_file = temp_path("reflection_test_write.h5");
  std::string temp_file_str = temp_file.string();

  // Write to file
  subset.write(temp_file_str);

  // Reload written file
  ReflectionTable reloaded(temp_file_str);

  auto column_names = subset.get_column_names();
  ASSERT_EQ(column_names, reloaded.get_column_names());

  for (const auto &name : column_names) {
    // Support double and int for now
    auto original_d = subset.column<double>(name);
    auto reloaded_d = reloaded.column<double>(name);

    if (original_d && reloaded_d) {
      const auto &a = original_d.value();
      const auto &b = reloaded_d.value();

      ASSERT_EQ(a.extent(0), b.extent(0));
      ASSERT_EQ(a.extent(1), b.extent(1));

      for (size_t i = 0; i < a.extent(0); ++i) {
        for (size_t j = 0; j < a.extent(1); ++j) {
          EXPECT_DOUBLE_EQ((a[i, j]), (b[i, j]));
        }
      }
      continue;
    }

    auto original_i = subset.column<int>(name);
    auto reloaded_i = reloaded.column<int>(name);

    if (original_i && reloaded_i) {
      const auto &a = original_i.value();
      const auto &b = reloaded_i.value();

      ASSERT_EQ(a.extent(0), b.extent(0));
      ASSERT_EQ(a.extent(1), b.extent(1));

      for (size_t i = 0; i < a.extent(0); ++i) {
        for (size_t j = 0; j < a.extent(1); ++j) {
          EXPECT_EQ((a[i, j]), (b[i, j]));
        }
      }
      continue;
    }

    std::cerr << "Skipping unsupported type or column not found: " << name
              << "\n";
  }
}

TEST_F(ReflectionTableTest, ExperimentMetadataRoundTrip) {
  // Load original table
  ReflectionTable table(test_file_path.string());

  // Verify that metadata was loaded from the original file
  const auto &ids = table.get_experiment_ids();
  const auto &names = table.get_identifiers();

  std::cout << "\nLoaded experiment_ids:\n";
  for (const auto &id : ids) {
    std::cout << "  - " << id << "\n";
  }

  std::cout << "Loaded identifiers:\n";
  for (const auto &s : names) {
    std::cout << "  - \"" << s << "\"\n";
  }

  ASSERT_FALSE(ids.empty()) << "experiment_ids not loaded from input file.";
  ASSERT_FALSE(names.empty()) << "identifiers not loaded from input file.";
  ASSERT_EQ(ids.size(), names.size()) << "Mismatch in metadata entry count.";

  // Take a small sample with at least one experiment reference
  std::vector<size_t> selected_rows = {0, 1};
  ReflectionTable subset = table.select(selected_rows);

  // Write to temp file
  std::filesystem::path temp_file = temp_path("reflection_test_metadata.h5");
  std::string temp_file_str = temp_file.string();

  std::cout << "Writing subset to: " << temp_file_str << "\n";
  subset.write(temp_file_str);

  // Reload from file
  ReflectionTable reloaded(temp_file_str);

  // Compare experiment_ids
  const auto &ids_reloaded = reloaded.get_experiment_ids();
  ASSERT_EQ(ids.size(), ids_reloaded.size());
  for (size_t i = 0; i < ids.size(); ++i) {
    std::cout << "ID[" << i << "]: original=" << ids[i]
              << " reloaded=" << ids_reloaded[i] << "\n";
    EXPECT_EQ(ids[i], ids_reloaded[i]);
  }

  // Compare identifiers
  const auto &names_reloaded = reloaded.get_identifiers();
  ASSERT_EQ(names.size(), names_reloaded.size());
  for (size_t i = 0; i < names.size(); ++i) {
    std::cout << "Identifier[" << i << "]: original=\"" << names[i]
              << "\" reloaded=\"" << names_reloaded[i] << "\"\n";
    EXPECT_EQ(names[i], names_reloaded[i]);
  }

  std::cout << "\n✅ Metadata round-trip test passed.\n";
  std::cout << "Inspect manually in HDFView if needed: " << temp_file_str
            << "\n";
}

TEST_F(ReflectionTableTest, EmptyTableWriteSucceeds) {
  ReflectionTable table;
  table.set_experiment_ids({1, 2, 3});
  table.set_identifiers({"a", "b", "c"});

  std::filesystem::path temp_file = temp_path("empty_table.h5");
  EXPECT_NO_THROW(table.write(temp_file.string()));

  ReflectionTable loaded(temp_file.string());
  EXPECT_TRUE(loaded.get_column_names().empty());
}

TEST_F(ReflectionTableTest, WriteAndReloadBoolColumn) {
  ReflectionTable table;
  table.set_experiment_ids({13, 42, 1997});
  table.set_identifiers({"Mars", "Phobos", "Deimos"});
  std::vector<bool> bool_data = {true, false, false, true};
  table.add_column("bool_flags", bool_data);

  std::filesystem::path temp_file = temp_path("reflection_test_write_bool.h5");
  table.write(temp_file.string());

  ReflectionTable loaded(temp_file.string());
  auto reloaded_col = loaded.column<ReflectionTable::BoolEnum>("bool_flags");

  ASSERT_TRUE(reloaded_col.has_value());
  const auto &span = reloaded_col.value();
  ASSERT_EQ(span.extent(0), bool_data.size());

  for (size_t i = 0; i < bool_data.size(); ++i) {
    EXPECT_EQ((span[i, 0]), (bool_data[i] ? ReflectionTable::BoolEnum::TRUE
                                          : ReflectionTable::BoolEnum::FALSE));
  }
}
#pragma endregion

#pragma region DIALS file format
/*
 * DIALS 3.31 refuses a .refl file unless its root carries file_type ==
 * "dials_processed_data" and file_version == 1, compared through h5py as
 * Python objects. The values are written out literally rather than taken
 * from the dx2 constants so a typo in those constants still fails here.
 * Type and dataspace are checked as well as value: a fixed-length string
 * reads back as bytes and a one-element array compares as an array, and
 * either one breaks the DIALS check while the value still looks right.
 */
TEST_F(ReflectionTableTest, WriteMarksFileAsDialsProcessedData) {
  ReflectionTable table;
  table.add_column<int>("id", std::vector<int>{0, 1});
  std::filesystem::path temp_file = temp_path("reflection_test_file_format.h5");
  table.write(temp_file.string());

  h5utils::H5File file(
      H5Fopen(temp_file.string().c_str(), H5F_ACC_RDONLY, H5P_DEFAULT));
  ASSERT_TRUE(file) << "Could not reopen " << temp_file;

  // file_type: scalar, variable-length string
  {
    ASSERT_GT(H5Aexists(file, "file_type"), 0)
        << "No file_type attribute on the file root";
    h5utils::H5Attr attr(H5Aopen(file, "file_type", H5P_DEFAULT));
    h5utils::H5Space space(H5Aget_space(attr));
    EXPECT_EQ(H5Sget_simple_extent_type(space), H5S_SCALAR)
        << "file_type is not scalar; h5py would return an array";

    h5utils::H5Type type(H5Aget_type(attr));
    ASSERT_EQ(H5Tget_class(type), H5T_STRING) << "file_type is not a string";
    EXPECT_GT(H5Tis_variable_str(type), 0)
        << "file_type is fixed-length; h5py would return bytes";

    // HDF5 does not convert between character sets, so read as UTF-8
    char *value = nullptr;
    h5utils::H5Type mem_type(H5Tcopy(H5T_C_S1));
    H5Tset_size(mem_type, H5T_VARIABLE);
    H5Tset_cset(mem_type, H5T_CSET_UTF8);
    ASSERT_GE(H5Aread(attr, mem_type, &value), 0) << "Could not read file_type";
    std::string read_value(value);
    H5free_memory(value);
    EXPECT_EQ(read_value, "dials_processed_data")
        << "file_type has the wrong value";
  }

  // file_version: scalar integer equal to 1
  {
    ASSERT_GT(H5Aexists(file, "file_version"), 0)
        << "No file_version attribute on the file root";
    h5utils::H5Attr attr(H5Aopen(file, "file_version", H5P_DEFAULT));
    h5utils::H5Space space(H5Aget_space(attr));
    EXPECT_EQ(H5Sget_simple_extent_type(space), H5S_SCALAR)
        << "file_version is not scalar; h5py would return an array";

    int64_t value = 0;
    ASSERT_GE(H5Aread(attr, H5T_NATIVE_INT64, &value), 0)
        << "Could not read file_version";
    EXPECT_EQ(value, 1) << "file_version has the wrong value";
  }
}

/*
 * The file-level attributes claim the DIALS layout, which puts each table
 * at /dials/<process>/<group>. A group path of any other shape writes a
 * file DIALS rejects, so write() warns; a path of the right shape must
 * stay quiet so the warning means something when it does appear.
 */
class DialsLayoutWarningTest
    : public ReflectionTableTest,
      public ::testing::WithParamInterface<std::pair<std::string, bool>> {};

TEST_P(DialsLayoutWarningTest, WriteWarnsOnlyWhenGroupIsOutsideDialsLayout) {
  const auto &[group, expect_warning] = GetParam();
  ReflectionTable table;
  table.add_column<int>("id", std::vector<int>{0, 1});
  std::filesystem::path temp_file = temp_path("reflection_test_layout.h5");

  ::testing::internal::CaptureStderr();
  table.write(temp_file.string(), group);
  std::string err = ::testing::internal::GetCapturedStderr();

  bool warned = err.find("/dials/<process>/<group>") != std::string::npos;
  EXPECT_EQ(warned, expect_warning)
      << "Group '" << group << "': layout warning "
      << (warned ? "raised" : "missing") << "; stderr was:\n"
      << err;
}

INSTANTIATE_TEST_SUITE_P(
    GroupPaths, DialsLayoutWarningTest,
    ::testing::Values(std::pair{std::string("/dials/processing/group_0"),
                                false},
                      std::pair{std::string("/dials/group_0"), true}));
#pragma endregion
