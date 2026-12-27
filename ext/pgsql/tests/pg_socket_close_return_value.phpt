--TEST--
Closing a pg_socket() stream returns true and keeps the connection open
--EXTENSIONS--
pgsql
--SKIPIF--
<?php include("inc/skipif.inc"); ?>
--FILE--
<?php
include('inc/config.inc');

$db = pg_connect($conn_str);
$socket = pg_socket($db);

var_dump(fclose($socket));
var_dump(pg_fetch_result(pg_query($db, "SELECT 'still open'"), 0, 0));
?>
--EXPECT--
bool(true)
string(10) "still open"
