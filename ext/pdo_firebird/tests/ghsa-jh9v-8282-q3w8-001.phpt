--TEST--
GHSA-jh9v-8282-q3w8: PDO Firebird returns uninitialized heap memory when a BLOB is shorter than its announced length (short read)
--EXTENSIONS--
pdo_firebird
--SKIPIF--
<?php require('skipif.inc'); ?>
--XLEAK--
A bug in firebird causes a memory leak when calling `isc_attach_database()`.
See https://github.com/FirebirdSQL/firebird/issues/7849
--FILE--
<?php
require_once "payload_server.inc";

$address = run_server(__DIR__ . "/ghsa-jh9v-8282-q3w8-001.data");

// no need to change the credentials; we're running against a fake server
$dsn = "firebird:dbname=inet://$address/test";
$username = 'SYSDBA';
$password = 'masterkey';

$dbh = new PDO($dsn, $username, $password, [PDO::ATTR_ERRMODE => PDO::ERRMODE_EXCEPTION]);
$query = $dbh->prepare("select * from test");
$query->execute();
var_dump($query->fetch(PDO::FETCH_NUM));
?>
--EXPECT--
array(2) {
  [0]=>
  string(4) "hihi"
  [1]=>
  string(3) "123"
}
