--TEST--
odbc_longreadlen() beyond SQLLEN on narrow SQLLEN
--EXTENSIONS--
odbc
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip SQLLEN is not narrower than zend_long on this platform");
}
include __DIR__ . "/config.inc";
$conn = @odbc_connect(ODBC_SQLITE_DSN, null, null);
if (!$conn) {
    die("skip requires the SQLite3 ODBC driver");
}
?>
--FILE--
<?php
/* The long read length is allocated as size_t and passed to SQLGetData() as
 * SQLLEN. Beyond SQLLEN it was silently truncated: SIZE_MAX + 5 read only 4
 * bytes, and SIZE_MAX allocated nothing, but then returned a string of SIZE_MAX
 * bytes read from that allocation. */
include __DIR__ . "/config.inc";
$conn = odbc_connect(ODBC_SQLITE_DSN, null, null);

$sqllenMax = 2 ** (PHP_SYS_SIZE * 8 - 1) - 1;
$sizeMax = 2 ** (PHP_SYS_SIZE * 8) - 1;

$lengths = [
    'SQLLEN_MAX'   => $sqllenMax,
    'SQLLEN_MAX+1' => $sqllenMax + 1,
    'SIZE_MAX'     => $sizeMax,
    'SIZE_MAX+5'   => $sizeMax + 5,
    'INT_MAX'      => PHP_INT_MAX,
];

foreach ($lengths as $label => $length) {
    $res = odbc_exec($conn, "SELECT 1");
    try {
        odbc_longreadlen($res, $length);
        echo "$label: accepted\n";
    } catch (Throwable $e) {
        echo "$label: ", $e::class, ": ", $e->getMessage(), "\n";
    }
}
?>
--EXPECTF--
SQLLEN_MAX: accepted
SQLLEN_MAX+1: ValueError: odbc_longreadlen(): Argument #2 ($length) must be less than or equal to %d
SIZE_MAX: ValueError: odbc_longreadlen(): Argument #2 ($length) must be less than or equal to %d
SIZE_MAX+5: ValueError: odbc_longreadlen(): Argument #2 ($length) must be less than or equal to %d
INT_MAX: ValueError: odbc_longreadlen(): Argument #2 ($length) must be less than or equal to %d
