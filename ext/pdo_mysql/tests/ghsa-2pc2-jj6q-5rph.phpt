--TEST--
GHSA-2pc2-jj6q-5rph: SQL injection with gb18030 (PDO::quote and emulated prepares)
--EXTENSIONS--
pdo_mysql
--SKIPIF--
<?php
require_once __DIR__ . '/mysql_pdo_test.inc';
MySQLPDOTest::skip();
try {
    MySQLPDOTest::factory('PDO', false, null, ['charset' => 'gb18030']);
} catch (PDOException $e) {
    die("skip Cannot set charset 'gb18030'");
}
?>
--FILE--
<?php
require_once __DIR__ . '/mysql_pdo_test.inc';
$db = MySQLPDOTest::factory('PDO', false, null, ['charset' => 'gb18030']);
$db->setAttribute(PDO::ATTR_EMULATE_PREPARES, true);
$db->setAttribute(PDO::ATTR_STRINGIFY_FETCHES, true);

var_dump(bin2hex($db->quote("\x81' OR 1=1 -- ")));
$stmt = $db->prepare("SELECT 'x' = ?");
$stmt->execute(["\x81' OR 1=1 -- "]);
var_dump($stmt->fetchColumn());
?>
--EXPECT--
string(34) "275c815c27204f5220313d31202d2d2027"
string(1) "0"
