--TEST--
GH-26414 (CHAR output parameter of EXECUTE PROCEDURE is read as VARCHAR)
--EXTENSIONS--
pdo_firebird
--SKIPIF--
<?php require 'skipif.inc'; ?>
--XLEAK--
A bug in firebird causes a memory leak when calling `isc_attach_database()`.
See https://github.com/FirebirdSQL/firebird/issues/7849
--FILE--
<?php
require 'testdb.inc';

$dbh = getDbConnection();
$dbh->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);
$dbh->exec("CREATE PROCEDURE gh26414 RETURNS (a CHAR(6), b CHAR(3) CHARACTER SET UTF8, c CHAR(4)) AS BEGIN a = '001254'; b = 'é'; c = NULL; END");

$stmt = $dbh->prepare('EXECUTE PROCEDURE gh26414');
$stmt->execute();
var_dump($stmt->fetch(PDO::FETCH_NUM));
$stmt->execute();
var_dump($stmt->fetch(PDO::FETCH_NUM));
?>
--EXPECT--
array(3) {
  [0]=>
  string(6) "001254"
  [1]=>
  string(4) "é  "
  [2]=>
  NULL
}
array(3) {
  [0]=>
  string(6) "001254"
  [1]=>
  string(4) "é  "
  [2]=>
  NULL
}
--CLEAN--
<?php
require 'testdb.inc';
$dbh = getDbConnection();
@$dbh->exec("DROP PROCEDURE gh26414");
unset($dbh);
?>
