--TEST--
PDO Common: PDO::FETCH_KEY_PAIR as default fetch mode with fetch() and foreach
--EXTENSIONS--
pdo
--SKIPIF--
<?php
$dir = getenv('REDIR_TEST_DIR');
if ($dir === false) {
    die('skip no driver');
}
require_once $dir . 'pdo_test.inc';
PDOTest::skip();
?>
--FILE--
<?php
if (getenv('REDIR_TEST_DIR') === false) {
    putenv('REDIR_TEST_DIR=' . __DIR__ . '/../../pdo/tests/');
}
require_once getenv('REDIR_TEST_DIR') . 'pdo_test.inc';
$db = PDOTest::factory();
$db->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);

$db->exec('CREATE TABLE pdo_fetch_key_pair_as_default (a VARCHAR(10), b VARCHAR(10), c VARCHAR(10))');
$db->exec("INSERT INTO pdo_fetch_key_pair_as_default VALUES ('k1', 'v1', 'x')");
$db->exec("INSERT INTO pdo_fetch_key_pair_as_default VALUES ('k2', 'v2', 'x')");
$db->exec("INSERT INTO pdo_fetch_key_pair_as_default VALUES ('k3', 'v3', 'x')");

$stmt = $db->query('SELECT a, b FROM pdo_fetch_key_pair_as_default ORDER BY a');
$stmt->setFetchMode(PDO::FETCH_KEY_PAIR);
var_dump($stmt->fetch());
foreach ($stmt as $row) {
    var_dump($row);
}

$stmt = $db->query('SELECT a, b, c FROM pdo_fetch_key_pair_as_default', PDO::FETCH_KEY_PAIR);
try {
    $stmt->fetch();
} catch (PDOException $e) {
    echo $e->getMessage(), "\n";
}
try {
    foreach ($stmt as $row) {
        var_dump($row);
    }
} catch (PDOException $e) {
    echo $e->getMessage(), "\n";
}
?>
--CLEAN--
<?php
require_once getenv('REDIR_TEST_DIR') . 'pdo_test.inc';
$db = PDOTest::factory();
PDOTest::dropTableIfExists($db, 'pdo_fetch_key_pair_as_default');
?>
--EXPECT--
array(1) {
  ["k1"]=>
  string(2) "v1"
}
array(1) {
  ["k2"]=>
  string(2) "v2"
}
array(1) {
  ["k3"]=>
  string(2) "v3"
}
SQLSTATE[HY000]: General error: PDO::FETCH_KEY_PAIR fetch mode requires the result set to contain exactly 2 columns.
SQLSTATE[HY000]: General error: PDO::FETCH_KEY_PAIR fetch mode requires the result set to contain exactly 2 columns.
