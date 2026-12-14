--TEST--
PDO Common: PDO::ATTR_ORACLE_NULLS with the array fetch modes
--EXTENSIONS--
pdo
--SKIPIF--
<?php
$dir = getenv('REDIR_TEST_DIR');
if (false == $dir) die('skip no driver');
require_once $dir . 'pdo_test.inc';
PDOTest::skip();
?>
--FILE--
<?php
if (getenv('REDIR_TEST_DIR') === false) putenv('REDIR_TEST_DIR='.__DIR__ . '/../../pdo/tests/');
require_once getenv('REDIR_TEST_DIR') . 'pdo_test.inc';
$db = PDOTest::factory();
$db->setAttribute(PDO::ATTR_STRINGIFY_FETCHES, false);

$nullable = $db->getAttribute(PDO::ATTR_DRIVER_NAME) === 'dblib' ? 'NULL' : '';
$db->exec("CREATE TABLE pdo_oracle_nulls_fetch_modes(id VARCHAR(10) NOT NULL PRIMARY KEY, a VARCHAR(10), b VARCHAR(10) $nullable)");
$db->exec("INSERT INTO pdo_oracle_nulls_fetch_modes VALUES('1', '', NULL)");

$modes = [
    'FETCH_ASSOC' => PDO::FETCH_ASSOC,
    'FETCH_NUM' => PDO::FETCH_NUM,
    'FETCH_BOTH' => PDO::FETCH_BOTH,
    'FETCH_OBJ' => PDO::FETCH_OBJ,
];

$db->setAttribute(PDO::ATTR_ORACLE_NULLS, PDO::NULL_EMPTY_STRING);
echo "PDO::NULL_EMPTY_STRING:\n";
foreach ($modes as $modeName => $mode) {
    $row = $db->query('SELECT id, a, b FROM pdo_oracle_nulls_fetch_modes')->fetch($mode);
    echo "  $modeName: ", get_debug_type($row), ' ', json_encode($row), "\n";
}
$rows = $db->query('SELECT id, a, b FROM pdo_oracle_nulls_fetch_modes')->fetchAll(PDO::FETCH_GROUP | PDO::FETCH_OBJ);
echo "  FETCH_GROUP|FETCH_OBJ: ", get_debug_type($rows[1][0]), ' ', json_encode($rows), "\n";

$db->setAttribute(PDO::ATTR_ORACLE_NULLS, PDO::NULL_TO_STRING);
echo "PDO::NULL_TO_STRING:\n";
foreach ($modes as $modeName => $mode) {
    $row = $db->query('SELECT id, a, b FROM pdo_oracle_nulls_fetch_modes')->fetch($mode);
    echo "  $modeName: ", get_debug_type($row), ' ', json_encode($row), "\n";
}
$rows = $db->query('SELECT id, a, b FROM pdo_oracle_nulls_fetch_modes')->fetchAll(PDO::FETCH_GROUP | PDO::FETCH_OBJ);
echo "  FETCH_GROUP|FETCH_OBJ: ", get_debug_type($rows[1][0]), ' ', json_encode($rows), "\n";

?>
--CLEAN--
<?php
require_once getenv('REDIR_TEST_DIR') . 'pdo_test.inc';
$db = PDOTest::factory();
PDOTest::dropTableIfExists($db, "pdo_oracle_nulls_fetch_modes");
?>
--EXPECT--
PDO::NULL_EMPTY_STRING:
  FETCH_ASSOC: array {"id":"1","a":null,"b":null}
  FETCH_NUM: array ["1",null,null]
  FETCH_BOTH: array {"id":"1","0":"1","a":null,"1":null,"b":null,"2":null}
  FETCH_OBJ: stdClass {"id":"1","a":null,"b":null}
  FETCH_GROUP|FETCH_OBJ: stdClass {"1":[{"a":null,"b":null}]}
PDO::NULL_TO_STRING:
  FETCH_ASSOC: array {"id":"1","a":"","b":""}
  FETCH_NUM: array ["1","",""]
  FETCH_BOTH: array {"id":"1","0":"1","a":"","1":"","b":"","2":""}
  FETCH_OBJ: stdClass {"id":"1","a":"","b":""}
  FETCH_GROUP|FETCH_OBJ: stdClass {"1":[{"a":"","b":""}]}
