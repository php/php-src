--TEST--
GH-26084 (Out-of-bounds read in php_sqlite3_authorizer for short ATTACH names with open_basedir)
--EXTENSIONS--
sqlite3
--INI--
open_basedir=.
--FILE--
<?php
$db = new SQLite3(":memory:");
var_dump($db->exec("ATTACH DATABASE '' AS aux"));
var_dump($db->exec("CREATE TABLE aux.t (id int)"));
?>
--EXPECT--
bool(true)
bool(true)
