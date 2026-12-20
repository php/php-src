--TEST--
Bug #64531 (SQLite3Result::fetchArray runs the query again) - SQLite3Stmt->execute
--EXTENSIONS--
sqlite3
--FILE--
<?php
$conn = new SQLite3(':memory:');
$conn->exec("CREATE TABLE foo (id INT)");

$stmt = $conn->prepare("INSERT INTO foo VALUES (1)");
$res = $stmt->execute();
$res->fetchArray();
$res->fetchArray();

$res = $conn->query("SELECT * FROM foo");
while (($row = $res->fetchArray(SQLITE3_NUM))) {
    var_dump($row);
}
?>
--EXPECT--
array(1) {
  [0]=>
  int(1)
}
