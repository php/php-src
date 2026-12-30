--TEST--
A connection left in a COPY does not hang at the end of the script
--EXTENSIONS--
pgsql
--SKIPIF--
<?php include("inc/skipif.inc"); ?>
--FILE--
<?php

include('inc/config.inc');

$out = pg_connect($conn_str, PGSQL_CONNECT_FORCE_NEW);
pg_query($out, 'COPY (SELECT 1) TO STDOUT');

$in = pg_connect($conn_str, PGSQL_CONNECT_FORCE_NEW);
pg_query($in, 'CREATE TEMP TABLE t(i int)');
pg_query($in, 'COPY t FROM STDIN');

$persistent = pg_pconnect($conn_str);
pg_query($persistent, 'COPY (SELECT 1) TO STDOUT');

echo "Done\n";
?>
--EXPECT--
Done
