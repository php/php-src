--TEST--
Persistent connection wrapper released while it is the notice context
--EXTENSIONS--
pgsql
--CREDITS--
shihchengwei-lab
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

$a = pg_pconnect($conn_str);
$b = pg_pconnect($conn_str);
$default = pg_connect($conn_str, PGSQL_CONNECT_FORCE_NEW);

_set_lc_messages($a);

pg_query($a, 'SET client_min_messages TO NOTICE;');

set_error_handler(function (int $errno, string $errstr) use (&$b) {
    echo $errstr, PHP_EOL;
    $b = null;
    return true;
});

var_dump(pg_query($a, 'DROP TABLE IF EXISTS pg_pconnect_notice_context_freed') instanceof PgSql\Result);
var_dump(pg_query($a, 'DROP TABLE IF EXISTS pg_pconnect_notice_context_freed') instanceof PgSql\Result);
var_dump(pg_query($a, 'SELECT 1') instanceof PgSql\Result);

restore_error_handler();

$b = pg_pconnect($conn_str);
$default = pg_connect($conn_str, PGSQL_CONNECT_FORCE_NEW);
unset($b);

var_dump(pg_query($a, 'DROP TABLE IF EXISTS pg_pconnect_notice_context_freed') instanceof PgSql\Result);

ini_set('pgsql.log_notice', '0');

$b = pg_pconnect($conn_str);
$default = pg_connect($conn_str, PGSQL_CONNECT_FORCE_NEW);
unset($a);

_set_lc_messages($b);

pg_query($b, 'DROP TABLE IF EXISTS pg_pconnect_notice_context_freed');
var_dump(pg_last_notice($b));
?>
--EXPECT--
pg_query(): NOTICE:  table "pg_pconnect_notice_context_freed" does not exist, skipping
bool(true)
bool(true)
bool(true)
bool(true)
string(74) "NOTICE:  table "pg_pconnect_notice_context_freed" does not exist, skipping"
