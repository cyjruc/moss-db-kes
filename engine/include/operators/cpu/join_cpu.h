/**
 * @file join.h
 * @brief CPU-side Join Probe & Mapping Operators.
 * @author Assistant Engineer (Refactored for TPDS Standard)
 * @version 2.0
 * @date 2025-12-31
 * * Optimization Highlights:
 * 1. Parallelism: Multi-threaded execution via OpenMP.
 * 2. Aliasing Hints: Usage of '__restrict__' to enable compiler vectorization.
 * 3. Robustness: Added type safety and proper header guards.
 */

#pragma once
#include <omp.h> // Dependency for parallel execution

namespace SSB_CPU {

/**
 * @brief Executes a Hash Join Probe (using a Perfect Hash Table / Direct Access Array).
 * * Scans a Foreign Key column, looks up values in a dimension table index (Lookup Table),
 * and maps the result to a destination vector with a scaling factor.
 * * Logic equivalent to: 
 * SELECT lookup_table[fk - 1] * factor 
 * FROM fk_column 
 * WHERE lookup_table[fk - 1] IS NOT NULL
 * * @param fk_column [in] The Foreign Key column (1-based indices expected).
 * @param row_count [in] Total number of rows to process.
 * @param lookup_table [in] The dimension table index (mapping FK -> GroupID).
 * @param output_vector [out] The result vector to store computed group IDs.
 * @param stride_factor [in] Factor to multiply the result by (for linearizing multi-dim Group IDs).
 */
inline void JoinProbeAndMap(
    const int* __restrict__ fk_column, 
    const int row_count, 
    const int* __restrict__ lookup_table, 
    int* __restrict__ output_vector, 
    const int stride_factor)
{
    // Use OpenMP to parallelize the loop across available CPU cores.
    // 'schedule(static)' is chosen because the workload per iteration is uniform (memory bound).
    #pragma omp parallel for schedule(static)
    for (int i = 0; i < row_count; i++)
    {
        // 1. Load Foreign Key (SSB uses 1-based indexing, so subtract 1)
        int fk_val = fk_column[i] - 1;
        
        // 2. Probe the Lookup Table (Perfect Hash / Direct Access)
        // Note: We assume fk_val is within bounds of lookup_table, as per SSB spec.
        int mapped_val = lookup_table[fk_val];

        // 3. Conditional Write (Simulates Inner Join behavior)
        // Only update if the key exists in the dimension table (mapped_val != -1).
        if (mapped_val != -1)
        {
            // Apply the stride factor (used for flattening multidimensional Group IDs)
            output_vector[i] = mapped_val * stride_factor;
        }
        // Logic Note: If mapped_val == -1, output_vector[i] retains its previous value.
        // This preserves the logic from the original code.
    }
}

/**
     * @brief Performs a CPU-based Probe operation using Direct Address Lookup (Perfect Hash Join).
     * * This operator executes the "Join" phase of the Star Schema Benchmark. It propagates 
     * filtering status and grouping IDs from a Parent Dimension (e.g., PART) down to a 
     * Child Table (e.g., LINEORDER).
     *
     * **Operational Logic:**
     * For each row 'i' in the Child Table:
     * 1. Check if the row is already valid based on `child_filter_mask`.
     * 2. If valid, retrieve the Foreign Key `k = child_fk_col[i]`.
     * 3. Look up the status/value in the Parent Table: `val = parent_lookup_table[k - 1]`.
     * 4. If the parent row is valid (`val != -1`), calculate the result: `val * stride`.
     * 5. Otherwise, mark the child row as invalid (`-1`).
     *
     * **Performance Note:**
     * The input mask check acts as a "Short-Circuit". If the child row is already filtered out,
     * we skip the random memory access to `parent_lookup_table`, which is critical for performance
     * when selectivity is high.
     *
     * @param child_fk_col        [in]  Pointer to the Foreign Key column in the Child Table (e.g., LO_PARTKEY).
     * @param num_rows            [in]  Total number of rows in the Child Table.
     * @param parent_lookup_table [in]  The compressed Group ID map or Filter map from the Parent Table.
     * @param child_filter_mask   [in]  Pointer to the current validity mask of the Child Table.
     * @param valid_filter_val    [in]  The value in `child_filter_mask` that indicates a "valid" row (usually 0).
     * @param output_buffer       [out] Buffer to store the resulting Global Group IDs or Filter Status.
     * @param stride              [in]  Multiplier for multi-dimensional Group ID calculation (1 for single dimension).
     */
    inline void JoinProbeAndMap(
        const int* __restrict__ child_fk_col,
        const size_t num_rows,
        const int* __restrict__ parent_lookup_table,
        const int* __restrict__ child_filter_mask,
        const int valid_filter_val,
        int* __restrict__ output_buffer,
        const int stride)
    {
        // OpenMP Parallelization:
        // 'schedule(static)' is chosen because the workload per iteration is nearly uniform (memory bound),
        // and static scheduling has the lowest overhead compared to dynamic or guided.
        #pragma omp parallel for schedule(static)
        for (size_t i = 0; i < num_rows; i++)
        {
            // ---------------------------------------------------------
            // Step 1: Input Mask Check (Early Exit Optimization)
            // ---------------------------------------------------------
            // Check if this tuple has survived previous filters.
            // Using __builtin_expect (if GCC/Clang) could optimize branch prediction here 
            // if we assume most data passes or fails, but we keep it standard C++ for now.
            if (child_filter_mask[i] != valid_filter_val) 
            {
                // Propagate invalid status (-1).
                // This ensures that subsequent operators know this row is dead.
                output_buffer[i] = -1; 
                continue; // Skip expensive memory lookup below
            }

            // ---------------------------------------------------------
            // Step 2: Foreign Key Resolution
            // ---------------------------------------------------------
            // SSB datasets use 1-based indexing for Foreign Keys.
            // We convert to 0-based indexing for direct array access.
            // Note: We assume data integrity (fk >= 1).
            int fk_index = child_fk_col[i] - 1;

            // ---------------------------------------------------------
            // Step 3: Parent Table Lookup (Random Access)
            // ---------------------------------------------------------
            // This is the most expensive operation due to potential L3 Cache misses.
            // 'parent_lookup_table' typically holds the Group ID from the dimension table.
            int parent_val = parent_lookup_table[fk_index];

            // ---------------------------------------------------------
            // Step 4: Join Logic & Stride Application
            // ---------------------------------------------------------
            // -1 indicates the parent row was filtered out.
            if (parent_val != -1)
            {
                // Match Found: Calculate Global Group ID.
                // Formula: GlobalID += LocalID * Stride
                // (e.g., for Group By Year, Brand: YearID * 1000 + BrandID)
                output_buffer[i] = parent_val * stride;
            }
            else
            {
                // Match Failed: Parent was filtered out, so Child is also filtered out.
                output_buffer[i] = -1;
            }
        }
    }

} // namespace SSB_CPU