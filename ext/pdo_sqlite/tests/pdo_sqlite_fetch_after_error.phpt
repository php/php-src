--TEST--
PDO SQLite: fetching after a fetch error does not run the statement again
--EXTENSIONS--
pdo_sqlite
--FILE--
<?php
$db = new PDO('sqlite::memory:', null, null, [PDO::ATTR_ERRMODE => PDO::ERRMODE_SILENT]);
$db->exec('CREATE TABLE t (x INTEGER)');
$db->exec('INSERT INTO t VALUES (1), (2), (3)');

$errors = [
    'SQLITE_ERROR' => 'abs(-9223372036854775807 - 1)',
    'SQLITE_TOOBIG' => 'zeroblob(2147483648)',
];
foreach ($errors as $name => $expr) {
    echo "$name\n";
    $stmt = $db->prepare("SELECT CASE x WHEN 2 THEN $expr ELSE x END FROM t");
    for ($i = 0; $i < 2; $i++) {
        var_dump($stmt->execute());
        var_dump($stmt->fetchColumn());
        var_dump($stmt->fetchColumn(), $stmt->errorInfo()[1]);
        var_dump($stmt->fetchColumn());
    }
}
?>
--EXPECT--
SQLITE_ERROR
bool(true)
int(1)
bool(false)
int(1)
bool(false)
bool(true)
int(1)
bool(false)
int(1)
bool(false)
SQLITE_TOOBIG
bool(true)
int(1)
bool(false)
int(18)
bool(false)
bool(true)
int(1)
bool(false)
int(18)
bool(false)
