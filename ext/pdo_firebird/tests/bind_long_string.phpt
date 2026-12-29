--TEST--
PDO_Firebird: a string parameter longer than 32767 bytes is refused, not truncated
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
$stmt = $dbh->prepare('SELECT CHAR_LENGTH(CAST(? AS VARCHAR(32765) CHARACTER SET OCTETS)) FROM RDB$DATABASE');

$stmt->execute([str_repeat('a', 32765)]);
var_dump($stmt->fetchColumn());

foreach ([32768, 65540] as $length) {
    try {
        $stmt->execute([str_repeat('a', $length)]);
        var_dump($stmt->fetchColumn());
    } catch (PDOException $e) {
        echo $e->getMessage(), "\n";
    }
}
?>
--EXPECT--
int(32765)
SQLSTATE[22001]: String data, right truncated: -999 String parameter is too long
SQLSTATE[22001]: String data, right truncated: -999 String parameter is too long
