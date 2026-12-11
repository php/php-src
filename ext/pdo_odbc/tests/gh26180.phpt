--TEST--
GH-26180 (SQLGetCursorName() length is not clamped before ZVAL_STRINGL())
--EXTENSIONS--
pdo_odbc
--XFAIL--
SQL Server rejects long cursor names that would trigger the bug
--SKIPIF--
<?php
require 'ext/pdo/tests/pdo_test.inc';
PDOTest::skip();
?>
--FILE--
<?php
require 'ext/pdo/tests/pdo_test.inc';
$db = PDOTest::test_factory(__DIR__ . '/common.phpt');
$stmt = $db->prepare("SELECT 1");
// the buffer is big enough for the As currently, and truncate past that
$new_cursor_prefix = str_repeat("A", 255);
$new_cursor_name = $new_cursor_prefix . str_repeat("B", 2);
$stmt->setAttribute(PDO::ATTR_CURSOR_NAME, $new_cursor_name);
$cursor_name = $stmt->getAttribute(PDO::ATTR_CURSOR_NAME);
var_dump($new_cursor_prefix == $cursor_name);
?>
--EXPECT--
bool(true)
