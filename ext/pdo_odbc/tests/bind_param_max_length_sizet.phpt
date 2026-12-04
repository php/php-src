--TEST--
pdo_odbc: bindParam() $maxLength beyond SQLLEN on narrow SQLLEN
--EXTENSIONS--
pdo_odbc
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip SQLLEN is not narrower than zend_long on this platform");
}
require __DIR__ . '/config.inc';
try {
    $pdo = new PDO(PDO_ODBC_SQLITE_DSN);
} catch (PDOException $e) {
    die("skip requires the SQLite3 ODBC driver");
}
?>
--FILE--
<?php
/* The maximum length of an output parameter sizes its buffer as SQLLEN.
 * Beyond SQLLEN it was silently truncated: SIZE_MAX + 5 bound a 4 byte buffer,
 * and SIZE_MAX a buffer of -1 bytes, into which the value was then copied. */
require __DIR__ . '/config.inc';
$pdo = new PDO(PDO_ODBC_SQLITE_DSN);
$pdo->setAttribute(PDO::ATTR_ERRMODE, PDO::ERRMODE_SILENT);

$sqllenMax = 2 ** (PHP_SYS_SIZE * 8 - 1) - 1;
$sizeMax = 2 ** (PHP_SYS_SIZE * 8) - 1;

$lengths = [
    'SIZE_MAX+5'   => $sizeMax + 5,
    'SQLLEN_MAX+1' => $sqllenMax + 1,
    'SIZE_MAX'     => $sizeMax,
    'INT_MAX'      => PHP_INT_MAX,
];

foreach ($lengths as $label => $length) {
    $stmt = $pdo->prepare('SELECT ? AS v');
    $v = 'abcdefghij';
    try {
        $stmt->bindParam(1, $v, PDO::PARAM_STR | PDO::PARAM_INPUT_OUTPUT, $length);
        echo "$label: bound\n";
    } catch (Throwable $e) {
        echo "$label: ", $e::class, ": ", $e->getMessage(), "\n";
        $stmt->bindParam(1, $v, PDO::PARAM_STR | PDO::PARAM_INPUT_OUTPUT, 64);
    }
    $stmt->execute();
    echo "$label: fetched ", var_export($stmt->fetchColumn(), true), "\n";
}
?>
--EXPECTF--
SIZE_MAX+5: ValueError: PDOStatement::bindParam(): Argument #4 ($maxLength) must be less than or equal to %d
SIZE_MAX+5: fetched 'abcdefghij'
SQLLEN_MAX+1: ValueError: PDOStatement::bindParam(): Argument #4 ($maxLength) must be less than or equal to %d
SQLLEN_MAX+1: fetched 'abcdefghij'
SIZE_MAX: ValueError: PDOStatement::bindParam(): Argument #4 ($maxLength) must be less than or equal to %d
SIZE_MAX: fetched 'abcdefghij'
INT_MAX: ValueError: PDOStatement::bindParam(): Argument #4 ($maxLength) must be less than or equal to %d
INT_MAX: fetched 'abcdefghij'
