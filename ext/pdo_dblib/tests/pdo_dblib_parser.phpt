--TEST--
PDO_DBLIB: Square-bracket identifiers are not scanned for placeholders
--EXTENSIONS--
pdo_dblib
--SKIPIF--
<?php
require __DIR__ . '/config.inc';
getDbConnection();
?>
--FILE--
<?php
require __DIR__ . '/config.inc';
$db = getDbConnection();
$db->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);

$queries = [
    ["SELECT ? AS [a?]", ['x']],
    ["SELECT :v AS [a:b]", ['v' => 'x']],
    ["SELECT ? AS [a]]?]", ['x']],
    ["SELECT 1 AS [a], ? AS [b], 2 AS [c]", ['x']],
    ["SELECT ? AS [a], ? AS [b]", ['x', 'y']],
];

foreach ($queries as [$sql, $params]) {
    $stmt = $db->prepare($sql);
    $stmt->execute($params);
    var_dump($stmt->fetch(PDO::FETCH_ASSOC));
}
?>
--EXPECT--
array(1) {
  ["a?"]=>
  string(1) "x"
}
array(1) {
  ["a:b"]=>
  string(1) "x"
}
array(1) {
  ["a]?"]=>
  string(1) "x"
}
array(3) {
  ["a"]=>
  int(1)
  ["b"]=>
  string(1) "x"
  ["c"]=>
  int(2)
}
array(2) {
  ["a"]=>
  string(1) "x"
  ["b"]=>
  string(1) "y"
}
