--TEST--
PDO_Firebird: bind PHP booleans to columns that are not BOOLEAN
--EXTENSIONS--
pdo_firebird
--SKIPIF--
<?php require('skipif.inc'); ?>
--XLEAK--
A bug in firebird causes a memory leak when calling `isc_attach_database()`.
See https://github.com/FirebirdSQL/firebird/issues/7849
--FILE--
<?php
require 'testdb.inc';

$dbh = getDbConnection();
$dbh->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);
$dbh->exec('CREATE TABLE bind_bool_non_boolean (id INT, s SMALLINT, i INTEGER, b BIGINT, n NUMERIC(5,2), v VARCHAR(5), f BOOLEAN)');

$stmt = $dbh->prepare('INSERT INTO bind_bool_non_boolean VALUES (?, ?, ?, ?, ?, ?, ?)');
foreach ([true, false] as $id => $value) {
    $stmt->bindValue(1, $id, PDO::PARAM_INT);
    for ($i = 2; $i <= 7; $i++) {
        $stmt->bindValue($i, $value, PDO::PARAM_BOOL);
    }
    $stmt->execute();
}

$flag = true;
$stmt = $dbh->prepare('SELECT id FROM bind_bool_non_boolean WHERE s = ? ORDER BY id');
$stmt->bindParam(1, $flag, PDO::PARAM_BOOL);
$stmt->execute();
var_dump($stmt->fetchColumn(), $flag);

foreach ($dbh->query('SELECT * FROM bind_bool_non_boolean ORDER BY id', PDO::FETCH_NUM) as $row) {
    echo json_encode($row), "\n";
}
?>
--CLEAN--
<?php
require 'testdb.inc';
$dbh = getDbConnection();
@$dbh->exec('DROP TABLE bind_bool_non_boolean');
?>
--EXPECTF--
int(0)
bool(true)
[0,1,1,%r(1|"1")%r,"1.00","1",true]
[1,0,0,%r(0|"0")%r,"0.00","0",false]
