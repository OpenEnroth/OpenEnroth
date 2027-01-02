#pragma once

/**
 * What `TsvReader` does with the spaces around a cell.
 */
enum class TsvSpaces {
    TSV_SPACES_TRIMMED, // Cells are trimmed before unquoting, so only a quoted cell keeps the spaces inside its quotes.
    TSV_SPACES_KEPT, // Cells keep all their spaces, and only a cell that starts with a quote is unquoted.
};
using enum TsvSpaces;
