--TEST--
PDO_Firebird: strings bound to BOOLEAN must be exactly "true" or "false"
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
$dbh->exec('CREATE TABLE bind_boolean_string_exact (id INT, f BOOLEAN)');

$stmt = $dbh->prepare('INSERT INTO bind_boolean_string_exact VALUES (?, ?)');
foreach (['true', 'FALSE', 'True', 'trueish', 'falsehood', 'tru', 'false '] as $id => $value) {
    try {
        $stmt->execute([$id, $value]);
        echo "$value: ok\n";
    } catch (PDOException $e) {
        echo "$value: ", $e->getMessage(), "\n";
    }
}

foreach ($dbh->query('SELECT id, f FROM bind_boolean_string_exact ORDER BY id') as $row) {
    echo $row['ID'], ' ', var_export($row['F'], true), "\n";
}
echo "done\n";
?>
--CLEAN--
<?php
require 'testdb.inc';
$dbh = getDbConnection();
@$dbh->exec('DROP TABLE bind_boolean_string_exact');
?>
--EXPECT--
true: ok
FALSE: ok
True: ok
trueish: SQLSTATE[HY105]: Invalid parameter type: -999 Cannot convert string to boolean
falsehood: SQLSTATE[HY105]: Invalid parameter type: -999 Cannot convert string to boolean
tru: SQLSTATE[HY105]: Invalid parameter type: -999 Cannot convert string to boolean
false : SQLSTATE[HY105]: Invalid parameter type: -999 Cannot convert string to boolean
0 true
1 false
2 true
done
