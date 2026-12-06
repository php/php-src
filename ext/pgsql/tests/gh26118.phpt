--TEST--
GH-26118 (pg_close() from an error handler while a notice is being processed)
--EXTENSIONS--
pgsql
--CREDITS--
br1p4v3s1
--SKIPIF--
<?php

include("inc/skipif.inc");

_skip_lc_messages($conn);

?>
--FILE--
<?php
include 'inc/config.inc';
include 'inc/lcmess.inc';

ini_set('pgsql.log_notice', '1');
ini_set('pgsql.ignore_notice', '0');

$db = pg_connect($conn_str);

_set_lc_messages($db);

pg_query($db, 'SET client_min_messages TO NOTICE;');

set_error_handler(function () use ($db) {
    pg_close($db);
    return true;
});

try {
    pg_query($db, 'DROP TABLE IF EXISTS gh26118_missing_table');
} catch (Error $e) {
    echo $e::class, ': ', $e->getMessage(), PHP_EOL;
}

restore_error_handler();

var_dump(pg_last_notice($db));
var_dump(pg_close($db));
?>
--EXPECT--
Error: pg_close(): Cannot close PostgreSQL connection while it is processing a notice
string(63) "NOTICE:  table "gh26118_missing_table" does not exist, skipping"
bool(true)
