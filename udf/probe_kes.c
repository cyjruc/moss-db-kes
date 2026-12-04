#include "postgres.h"
#include "fmgr.h"
PG_MODULE_MAGIC;
PG_FUNCTION_INFO_V1(kes_probe);
Datum kes_probe(PG_FUNCTION_ARGS) {
    if (PG_NARGS() > 0) {
        text *t = PG_GETARG_TEXT_PP(0);
        PG_RETURN_TEXT_P(t);
    }
    PG_RETURN_TEXT_P(cstring_to_text("KES magic OK"));
}
