--TEST--
GH-26053 (Odbc\Result not freed when its last reference is dropped)
--EXTENSIONS--
odbc
--INI--
odbc.allow_persistent=1
--SKIPIF--
<?php
include __DIR__ . "/config.inc";
$conn = @odbc_connect(ODBC_SQLITE_DSN, null, null);
if (!$conn) {
    die("skip requires the SQLite3 ODBC driver");
}
?>
--FILE--
<?php
include __DIR__ . "/config.inc";

foreach (['odbc_connect', 'odbc_pconnect'] as $connect) {
    echo "$connect:\n";
    $conn = $connect(ODBC_SQLITE_DSN, null, null);

    $r = odbc_exec($conn, "SELECT 1");
    $weak = WeakReference::create($r);
    $r = odbc_exec($conn, "SELECT 2");
    echo "overwritten result freed: "; var_dump($weak->get() === null);

    $weak = WeakReference::create($r);
    unset($r);
    echo "unset result freed: "; var_dump($weak->get() === null);

    $stmt = odbc_prepare($conn, "SELECT ?");
    $weak = WeakReference::create($stmt);
    unset($stmt);
    echo "unset prepared statement freed: "; var_dump($weak->get() === null);

    $r = odbc_exec($conn, "SELECT 3");
    odbc_close($conn);
    try {
        odbc_fetch_row($r);
    } catch (Error $e) {
        echo $e::class, ": ", $e->getMessage(), PHP_EOL;
    }
    unset($r);
}
?>
--EXPECT--
odbc_connect:
overwritten result freed: bool(true)
unset result freed: bool(true)
unset prepared statement freed: bool(true)
Error: ODBC result has already been closed
odbc_pconnect:
overwritten result freed: bool(true)
unset result freed: bool(true)
unset prepared statement freed: bool(true)
Error: ODBC result has already been closed
