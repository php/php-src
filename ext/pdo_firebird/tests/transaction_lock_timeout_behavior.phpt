--TEST--
PDO_Firebird: transaction lock timeout (Testing for behavior)
--EXTENSIONS--
pdo_firebird
--SKIPIF--
<?php require('skipif.inc'); ?>
--FILE--
<?php

require("testdb.inc");

$table = 'txn_lock_timeout_behavior';

$dbh_other = new PDO(PDO_FIREBIRD_TEST_DSN, PDO_FIREBIRD_TEST_USER, PDO_FIREBIRD_TEST_PASS);
$dbh_other->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);
$dbh_other->exec("CREATE TABLE {$table} (id INT NOT NULL PRIMARY KEY, val INT)");
$dbh_other->exec("INSERT INTO {$table} VALUES (1, 0)");

/* keeps an uncommitted update on the row with id = 1 */
function lock_row(PDO $dbh, string $table): void
{
    $dbh->beginTransaction();
    $dbh->exec("UPDATE {$table} SET val = val + 1 WHERE id = 1");
}

function try_update(PDO $dbh, string $table, bool $manual_txn): void
{
    $start = microtime(true);
    try {
        if ($manual_txn) {
            $dbh->beginTransaction();
        }
        $dbh->exec("UPDATE {$table} SET val = val + 10 WHERE id = 1");
        echo "NG: no conflict\n";
    } catch (PDOException $e) {
        $elapsed = microtime(true) - $start;
        echo "conflict\n";
        echo $elapsed < 5 ? "finished before 5 seconds\n" : "NG: waited {$elapsed} seconds\n";
        echo $elapsed >= 0.9 ? "waited at least 1 second\n" : "did not wait\n";
    }
    if ($dbh->inTransaction()) {
        $dbh->rollBack();
    }
}

foreach ([
    'no wait, manual transaction' => [0, true],
    'no wait, autocommit' => [0, false],
    'lock timeout 2, manual transaction' => [2, true],
    'lock timeout 2, autocommit' => [2, false],
] as $label => [$timeout, $manual_txn]) {
    echo "========== {$label} ==========\n";
    $dbh = new PDO(
        PDO_FIREBIRD_TEST_DSN,
        PDO_FIREBIRD_TEST_USER,
        PDO_FIREBIRD_TEST_PASS,
        [
            PDO::ATTR_ERRMODE => PDO::ERRMODE_EXCEPTION,
            Pdo\Firebird::TRANSACTION_ISOLATION_LEVEL => Pdo\Firebird::READ_COMMITTED,
            Pdo\Firebird::LOCK_TIMEOUT => $timeout,
        ],
    );
    lock_row($dbh_other, $table);
    try_update($dbh, $table, $manual_txn);
    $dbh_other->rollBack();
    unset($dbh);
}

echo "========== setAttribute applies to the next transaction ==========\n";
$dbh = new PDO(
    PDO_FIREBIRD_TEST_DSN,
    PDO_FIREBIRD_TEST_USER,
    PDO_FIREBIRD_TEST_PASS,
    [
        PDO::ATTR_ERRMODE => PDO::ERRMODE_EXCEPTION,
        Pdo\Firebird::TRANSACTION_ISOLATION_LEVEL => Pdo\Firebird::READ_COMMITTED,
    ],
);
$dbh->setAttribute(Pdo\Firebird::LOCK_TIMEOUT, 0);
lock_row($dbh_other, $table);
try_update($dbh, $table, true);
$dbh_other->rollBack();

echo "========== no conflict after the lock is released ==========\n";
$dbh->beginTransaction();
var_dump($dbh->exec("UPDATE {$table} SET val = val + 10 WHERE id = 1"));
$dbh->commit();
var_dump($dbh->query("SELECT val FROM {$table} WHERE id = 1")->fetchColumn());

unset($dbh);
unset($dbh_other);
echo "done!\n";
?>
--CLEAN--
<?php
require 'testdb.inc';
$dbh = getDbConnection();
@$dbh->exec('DROP TABLE txn_lock_timeout_behavior');
unset($dbh);
?>
--EXPECT--
========== no wait, manual transaction ==========
conflict
finished before 5 seconds
did not wait
========== no wait, autocommit ==========
conflict
finished before 5 seconds
did not wait
========== lock timeout 2, manual transaction ==========
conflict
finished before 5 seconds
waited at least 1 second
========== lock timeout 2, autocommit ==========
conflict
finished before 5 seconds
waited at least 1 second
========== setAttribute applies to the next transaction ==========
conflict
finished before 5 seconds
did not wait
========== no conflict after the lock is released ==========
int(1)
int(10)
done!
