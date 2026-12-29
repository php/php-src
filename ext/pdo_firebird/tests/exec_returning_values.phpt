--TEST--
PDO_Firebird: exec() of statements that return values
--EXTENSIONS--
pdo_firebird
--SKIPIF--
<?php
require('skipif.inc');
if (PHP_INT_MAX <= 2147483647) {
    die('skip only 64 bit');
}
?>
--XLEAK--
A bug in firebird causes a memory leak when calling `isc_attach_database()`.
See https://github.com/FirebirdSQL/firebird/issues/7849
--FILE--
<?php
require 'testdb.inc';

$dbh = getDbConnection();
$dbh->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);

$dbh->exec('CREATE TABLE exec_returning_values (id INT, name VARCHAR(10))');
$dbh->exec(<<<'SQL'
    CREATE PROCEDURE exec_returning_values_proc RETURNS (a INT, b VARCHAR(10))
    AS BEGIN a = 1; b = 'one'; END
SQL);

var_dump($dbh->exec('SELECT 1 FROM RDB$DATABASE'));
var_dump($dbh->exec('SELECT 1, 2, 3 FROM RDB$DATABASE'));
var_dump($dbh->exec('EXECUTE PROCEDURE exec_returning_values_proc'));
var_dump($dbh->exec("INSERT INTO exec_returning_values VALUES (1, 'a') RETURNING id"));
var_dump($dbh->exec("INSERT INTO exec_returning_values VALUES (2, 'b') RETURNING id, name"));
var_dump($dbh->exec("UPDATE exec_returning_values SET name = 'c' WHERE id = 1"));
var_dump($dbh->query('SELECT COUNT(*) FROM exec_returning_values')->fetchColumn());
echo "done\n";
?>
--CLEAN--
<?php
require 'testdb.inc';
$dbh = getDbConnection();
@$dbh->exec('DROP PROCEDURE exec_returning_values_proc');
@$dbh->exec('DROP TABLE exec_returning_values');
?>
--EXPECT--
int(0)
int(0)
int(0)
int(1)
int(1)
int(1)
int(2)
done
