--TEST--
PDO Common: column numbers outside the int range are invalid
--EXTENSIONS--
pdo
--SKIPIF--
<?php
if (PHP_INT_SIZE != 8) die('skip 64-bit only');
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

$db->exec('CREATE TABLE pdo_column_number_out_of_int_range(a int, b int)');
$db->exec('INSERT INTO pdo_column_number_out_of_int_range VALUES(10, 20)');
$sql = 'SELECT a, b FROM pdo_column_number_out_of_int_range';

try {
    var_dump($db->query($sql)->fetchColumn(4294967296));
} catch (ValueError $e) {
    echo $e->getMessage(), "\n";
}

$stmt = $db->query($sql);
$stmt->setFetchMode(PDO::FETCH_COLUMN, 4294967296);
try {
    var_dump($stmt->fetch());
} catch (ValueError $e) {
    echo $e->getMessage(), "\n";
}
?>
--CLEAN--
<?php
require_once getenv('REDIR_TEST_DIR') . 'pdo_test.inc';
$db = PDOTest::factory();
PDOTest::dropTableIfExists($db, "pdo_column_number_out_of_int_range");
?>
--EXPECT--
Invalid column index
Invalid column index
