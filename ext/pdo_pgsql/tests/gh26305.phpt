--TEST--
GH-26305 (pdo_pgsql: use-after-free when a re-executed statement omits a bound parameter)
--EXTENSIONS--
pdo_pgsql
--SKIPIF--
<?php
require __DIR__ . '/config.inc';
require __DIR__ . '/../../../ext/pdo/tests/pdo_test.inc';
PDOTest::skip();
?>
--CREDITS--
Yun Dou
--FILE--
<?php
require __DIR__ . '/../../../ext/pdo/tests/pdo_test.inc';
$pdo = PDOTest::test_factory(__DIR__ . '/common.phpt');
$pdo->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);
$pdo->setAttribute(PDO::ATTR_EMULATE_PREPARES, false);

$stmt = $pdo->prepare('SELECT :a::text, :b::text');
$stmt->execute([
    ':a' => str_repeat('A', 64),
    ':b' => str_repeat('B', 64),
]);
var_dump($stmt->fetch(PDO::FETCH_NUM));

try {
    $stmt->execute([':b' => 'only_b']);
} catch (PDOException $e) {
    echo $e::class, ': ', $e->getCode(), PHP_EOL;
}
?>
--EXPECT--
array(2) {
  [0]=>
  string(64) "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
  [1]=>
  string(64) "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB"
}
PDOException: 08P01
