--TEST--
pg_lo_read() $length beyond size_t
--EXTENSIONS--
pgsql
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip size_t is not narrower than zend_long on this platform");
}
include("inc/skipif.inc");
?>
--FILE--
<?php
/* libpq rejects lengths above INT_MAX, so like on 64-bit these must fail.
 * Beyond SIZE_MAX the length was silently truncated, so for example
 * $sizeMax + 4 read 3 bytes, and above PHP_STRING_MAX_LENGTH the
 * allocation size wrapped around. */
include('inc/config.inc');

$db = pg_connect($conn_str);
pg_exec($db, "BEGIN");
$oid = pg_lo_create($db);
$handle = pg_lo_open($db, $oid, "w+");
pg_lo_write($handle, "abcdefghij");

$sizeMax = 2 ** (PHP_SYS_SIZE * 8) - 1;
$lengths = [
    '$sizeMax + 4' => $sizeMax + 4,
    '$sizeMax + 1' => $sizeMax + 1,
    '$sizeMax' => $sizeMax,
    'PHP_STRING_MAX_LENGTH + 1' => PHP_STRING_MAX_LENGTH + 1,
    'PHP_INT_MAX' => PHP_INT_MAX,
];

foreach ($lengths as $label => $length) {
    pg_lo_seek($handle, 0, PGSQL_SEEK_SET);
    echo "pg_lo_read(..., $label): ";
    var_dump(pg_lo_read($handle, $length));
}

pg_lo_close($handle);
pg_exec($db, "ROLLBACK");
?>
--EXPECT--
pg_lo_read(..., $sizeMax + 4): bool(false)
pg_lo_read(..., $sizeMax + 1): bool(false)
pg_lo_read(..., $sizeMax): bool(false)
pg_lo_read(..., PHP_STRING_MAX_LENGTH + 1): bool(false)
pg_lo_read(..., PHP_INT_MAX): bool(false)
