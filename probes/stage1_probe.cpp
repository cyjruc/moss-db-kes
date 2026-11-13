#include "postgres.h"
#include "fmgr.h"

extern "C" {
    PG_MODULE_MAGIC;
    PG_FUNCTION_INFO_V1(moss_stage1_probe);

    Datum moss_stage1_probe(PG_FUNCTION_ARGS) {
        PG_RETURN_INT32(1);
    }
}
