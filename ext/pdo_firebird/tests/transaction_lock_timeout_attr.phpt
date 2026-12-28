--TEST--
PDO_Firebird: transaction lock timeout (Testing for setting attribute)
--EXTENSIONS--
pdo_firebird
--SKIPIF--
<?php require('skipif.inc'); ?>
--FILE--
<?php

require("testdb.inc");

echo "========== Default ==========\n";
$dbh = new PDO(PDO_FIREBIRD_TEST_DSN, PDO_FIREBIRD_TEST_USER, PDO_FIREBIRD_TEST_PASS);
var_dump($dbh->getAttribute(Pdo\Firebird::LOCK_TIMEOUT));
unset($dbh);

echo "\n========== Set attr in construct ==========\n";
foreach ([-1, 0, 1, 32767] as $value) {
    $dbh = new PDO(
        PDO_FIREBIRD_TEST_DSN,
        PDO_FIREBIRD_TEST_USER,
        PDO_FIREBIRD_TEST_PASS,
        [Pdo\Firebird::LOCK_TIMEOUT => $value],
    );
    var_dump($dbh->getAttribute(Pdo\Firebird::LOCK_TIMEOUT));
    unset($dbh);
}

foreach ([-2, 32768, null, 'abc'] as $value) {
    try {
        $dbh = new PDO(
            PDO_FIREBIRD_TEST_DSN,
            PDO_FIREBIRD_TEST_USER,
            PDO_FIREBIRD_TEST_PASS,
            [Pdo\Firebird::LOCK_TIMEOUT => $value],
        );
        echo "NG: no exception for " . var_export($value, true) . "\n";
    } catch (ValueError|TypeError $e) {
        echo get_class($e), ': ', $e->getMessage() . "\n";
    }
}

foreach (['5', false] as $value) {
    $dbh = new PDO(
        PDO_FIREBIRD_TEST_DSN,
        PDO_FIREBIRD_TEST_USER,
        PDO_FIREBIRD_TEST_PASS,
        [Pdo\Firebird::LOCK_TIMEOUT => $value],
    );
    var_dump($dbh->getAttribute(Pdo\Firebird::LOCK_TIMEOUT));
    unset($dbh);
}

echo "\n========== Set attr in setAttribute ==========\n";
$dbh = new PDO(PDO_FIREBIRD_TEST_DSN, PDO_FIREBIRD_TEST_USER, PDO_FIREBIRD_TEST_PASS);
foreach ([0, 10, -1] as $value) {
    var_dump($dbh->setAttribute(Pdo\Firebird::LOCK_TIMEOUT, $value));
    var_dump($dbh->getAttribute(Pdo\Firebird::LOCK_TIMEOUT));
}

foreach ([-2, 32768, null, 'abc'] as $value) {
    try {
        $dbh->setAttribute(Pdo\Firebird::LOCK_TIMEOUT, $value);
        echo "NG: no exception for " . var_export($value, true) . "\n";
    } catch (ValueError|TypeError $e) {
        echo get_class($e), ': ', $e->getMessage() . "\n";
    }
}
var_dump($dbh->getAttribute(Pdo\Firebird::LOCK_TIMEOUT));

echo "\n========== Set attr in setAttribute while transaction ==========\n";
$dbh->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_EXCEPTION);
$dbh->beginTransaction();
try {
    $dbh->setAttribute(Pdo\Firebird::LOCK_TIMEOUT, 5);
} catch (PDOException $e) {
    echo $e->getMessage() . "\n";
}
try {
    $dbh->setAttribute(Pdo\Firebird::LOCK_TIMEOUT, -2);
} catch (ValueError $e) {
    echo get_class($e), ': ', $e->getMessage() . "\n";
}
var_dump($dbh->getAttribute(Pdo\Firebird::LOCK_TIMEOUT));
$dbh->commit();

var_dump($dbh->setAttribute(Pdo\Firebird::LOCK_TIMEOUT, 5));
var_dump($dbh->getAttribute(Pdo\Firebird::LOCK_TIMEOUT));

unset($dbh);
echo "done!\n";
?>
--EXPECT--
========== Default ==========
int(-1)

========== Set attr in construct ==========
int(-1)
int(0)
int(1)
int(32767)
ValueError: Pdo\Firebird::LOCK_TIMEOUT must be -1 (wait), 0 (no wait) or between 1 and 32767 seconds
ValueError: Pdo\Firebird::LOCK_TIMEOUT must be -1 (wait), 0 (no wait) or between 1 and 32767 seconds
TypeError: Attribute value must be of type int for selected attribute, null given
TypeError: Attribute value must be of type int for selected attribute, string given
int(5)
int(0)

========== Set attr in setAttribute ==========
bool(true)
int(0)
bool(true)
int(10)
bool(true)
int(-1)
ValueError: Pdo\Firebird::LOCK_TIMEOUT must be -1 (wait), 0 (no wait) or between 1 and 32767 seconds
ValueError: Pdo\Firebird::LOCK_TIMEOUT must be -1 (wait), 0 (no wait) or between 1 and 32767 seconds
TypeError: Attribute value must be of type int for selected attribute, null given
TypeError: Attribute value must be of type int for selected attribute, string given
int(-1)

========== Set attr in setAttribute while transaction ==========
SQLSTATE[HY000]: General error: Cannot change lock timeout while a transaction is already open
ValueError: Pdo\Firebird::LOCK_TIMEOUT must be -1 (wait), 0 (no wait) or between 1 and 32767 seconds
int(-1)
bool(true)
int(5)
done!
