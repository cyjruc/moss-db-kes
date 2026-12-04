// ===== MOSS UDF 壳的 KES (KingbaseES V009R002C016, PostgreSQL 12.1) 适配版 =====
// 相对 openGauss 原版的三处关键差异（都因 KES 是 C 编译后端 + 改了符号名 + 改了结构布局）：
//   1) extern "C" 包住 postgres.h/fmgr.h —— KES 后端导出未修饰 C 符号(errmsg/errstart/errfinish)，
//      而 openGauss 后端是 g++ 编译(导出修饰符号 _Z6errmsgPKcz)。
//   2) #define palloc kes_alloc —— KES 把 palloc 改名。
//   3) KES 的 FunctionCallInfoData 布局与 vanilla PG12.1 不同：反汇编 hstore.so(KES 头编译)实证
//      args[0].value 在偏移 120(0x78)、args[1].value 在偏移 136(0x88)、每个 NullableDatum 16 字节。
//      故不能用 vanilla 的 PG_GETARG_DATUM/PG_NARGS 宏，改为按偏移直读；1 参/2 参拆成两个函数。

extern "C" {
#include "postgres.h"
#include "fmgr.h"
}

extern "C" void *kes_alloc(Size size);
#define palloc kes_alloc

#include <sys/time.h>
#include <string>
#include <cstring>

// KES FunctionCallInfoData 的 args[] 起点偏移（hstore.so 反汇编实证）
#define KES_ARGS_BASE_OFFSET   120
#define KES_NULLABLE_DATUM_SIZE 16

extern "C" const char* moss_backend_load();
extern "C" const char* moss_backend_execute(const char* query_json, double* parse_ms, double* gpu_ms, double* analysis_ms);

static inline Datum kes_arg_value(FunctionCallInfo fcinfo, int n)
{
    return *(Datum *)((char *)fcinfo + KES_ARGS_BASE_OFFSET + (size_t)n * KES_NULLABLE_DATUM_SIZE);
}

static std::string run_query(FunctionCallInfo fcinfo, bool has_mode_arg)
{
    struct timeval t0, t1;
    gettimeofday(&t0, NULL);

    text *jql_text = (text *) DatumGetPointer(kes_arg_value(fcinfo, 0));
    size_t jql_len = VARSIZE_ANY_EXHDR(jql_text);
    std::string jql_string(VARDATA_ANY(jql_text), jql_len);

    bool debug_mode = false;
    if (has_mode_arg) {
        text *mode_text = (text *) DatumGetPointer(kes_arg_value(fcinfo, 1));
        size_t mode_len = VARSIZE_ANY_EXHDR(mode_text);
        std::string mode_string(VARDATA_ANY(mode_text), mode_len);
        if (mode_string == "debug") {
            debug_mode = true;
        }
    }

    double parse_ms = 0.0, gpu_ms = 0.0, analysis_ms = 0.0;
    const char* engine_output = moss_backend_execute(jql_string.c_str(), &parse_ms, &gpu_ms, &analysis_ms);

    gettimeofday(&t1, NULL);
    double total_udf_ms = ((t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_usec - t0.tv_usec) / 1000.0);

    double pure_time_ms = parse_ms + gpu_ms + analysis_ms;
    double overhead_ms = total_udf_ms - pure_time_ms;

    std::string final_display = "\n";
    final_display += engine_output;

    if (debug_mode) {
        final_display += "================================================================================\n";
        final_display += "        ⚙️  Query Performance Summary        \n";
        final_display += "================================================================================\n";
        final_display += " [Time] 1. Plan Parsing Time (CPU side): " + std::to_string(parse_ms) + " ms\n";
        final_display += " [Time] 2. GPU Exec Time (GPU side): " + std::to_string(gpu_ms) + " ms\n";
        final_display += " [Time] 3. Result Analy Time (CPU side): " + std::to_string(analysis_ms) + " ms\n";
        final_display += " -------------------------------------------------------------------------------\n";
        final_display += " [Time] Total Pure Exec Time: " + std::to_string(pure_time_ms) + " ms\n";
        final_display += "================================================================================\n";
    } else {
        final_display += "================================================================================\n";
        final_display += " [Result Analyze Time (CPU side)]: " + std::to_string(analysis_ms) + " ms\n";
        final_display += "================================================================================\n";
    }
    return final_display;
}

extern "C" {
    PG_MODULE_MAGIC;

    PG_FUNCTION_INFO_V1(moss_load_func);
    Datum moss_load_func(PG_FUNCTION_ARGS) {
        struct timeval t0, t1;
        gettimeofday(&t0, NULL);

        const char* load_error = moss_backend_load();
        if (load_error != nullptr) {
            ereport(ERROR, (errmsg("%s", load_error)));
        }

        gettimeofday(&t1, NULL);
        double load_time = ((t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_usec - t0.tv_usec) / 1000.0);

        std::string res = "MOSS-DB Engine successfully loaded into Memory & GPU!\nInitialization Time: " + std::to_string(load_time) + " ms.";

        text *result_text = (text *)palloc(res.length() + VARHDRSZ);
        SET_VARSIZE(result_text, res.length() + VARHDRSZ);
        memcpy(VARDATA(result_text), res.c_str(), res.length());

        PG_RETURN_TEXT_P(result_text);
    }

    PG_FUNCTION_INFO_V1(moss_query_func);
    Datum moss_query_func(PG_FUNCTION_ARGS) {
        std::string out = run_query(fcinfo, false);
        text *result_text = (text *)palloc(out.length() + VARHDRSZ);
        SET_VARSIZE(result_text, out.length() + VARHDRSZ);
        memcpy(VARDATA(result_text), out.c_str(), out.length());
        PG_RETURN_TEXT_P(result_text);
    }

    PG_FUNCTION_INFO_V1(moss_query_func2);
    Datum moss_query_func2(PG_FUNCTION_ARGS) {
        std::string out = run_query(fcinfo, true);
        text *result_text = (text *)palloc(out.length() + VARHDRSZ);
        SET_VARSIZE(result_text, out.length() + VARHDRSZ);
        memcpy(VARDATA(result_text), out.c_str(), out.length());
        PG_RETURN_TEXT_P(result_text);
    }
}
