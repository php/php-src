--TEST--
odbc.defaultlrl beyond SQLLEN on narrow SQLLEN
--EXTENSIONS--
odbc
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip SQLLEN is not narrower than zend_long on this platform");
}
?>
--FILE--
<?php
/* odbc.defaultlrl is the default long read length of a result, which is
 * allocated as size_t and passed to SQLGetData() as SQLLEN. Beyond SQLLEN it
 * was silently truncated, just like odbc_longreadlen(). */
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
    ini_set('odbc.defaultlrl', '4096');
    $old = @ini_set('odbc.defaultlrl', (string) $length);
    $error = error_get_last()['message'] ?? 'none';
    error_clear_last();
    echo "$label: ", var_export($old, true), ", ", ini_get('odbc.defaultlrl'), ", $error\n";
}
?>
--EXPECTF--
SQLLEN_MAX: '4096', %d, none
SQLLEN_MAX+1: false, 4096, Invalid "odbc.defaultlrl" setting. Should be less than or equal to %d
SIZE_MAX: false, 4096, Invalid "odbc.defaultlrl" setting. Should be less than or equal to %d
SIZE_MAX+5: false, 4096, Invalid "odbc.defaultlrl" setting. Should be less than or equal to %d
INT_MAX: false, 4096, Invalid "odbc.defaultlrl" setting. Should be less than or equal to %d
