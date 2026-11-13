-- openGauss 5.0 single-node registration, for one client calling serially.
-- NOT FENCED is explicit; proc_srclib is a library staging directory.
BEGIN;

-- 1. Register Engine Initialization Function
CREATE OR REPLACE FUNCTION openjql_load() 
RETURNS TEXT 
AS '$libdir/proc_srclib/moss_engine.so', 'moss_load_func'
LANGUAGE C STRICT VOLATILE NOT FENCED NOT SHIPPABLE;

-- 2. Register Query Execution Function (Standard Mode)
CREATE OR REPLACE FUNCTION openjql(query_file TEXT) 
RETURNS TEXT 
AS '$libdir/proc_srclib/moss_engine.so', 'moss_query_func'
LANGUAGE C STRICT VOLATILE NOT FENCED NOT SHIPPABLE;

-- 3. Register Query Execution Function (Debug/Profiling Mode)
CREATE OR REPLACE FUNCTION openjql(query_file TEXT, mode TEXT) 
RETURNS TEXT 
AS '$libdir/proc_srclib/moss_engine.so', 'moss_query_func'
LANGUAGE C STRICT VOLATILE NOT FENCED NOT SHIPPABLE;

COMMIT;
