--TEST--
GH-26422 (UAF in ArrayObject when using a resource as offset)
--FILE--
<?php
$r = fopen(__FILE__, 'r');

echo "unset() with the object released by the error handler:\n";
$a = new ArrayObject([]);
set_error_handler(function ($errno, $errstr) {
    echo $errstr, "\n";
    $GLOBALS['a'] = null;
});
unset($a[$r]);
var_dump($a);

echo "isset() with the object released by the error handler:\n";
$a = new ArrayObject([]);
var_dump(isset($a[$r]));
var_dump($a);

echo "empty() with the object released by the error handler:\n";
$a = new ArrayObject([]);
var_dump(empty($a[$r]));
var_dump($a);

echo "isset() with the storage replaced by the error handler:\n";
$a = new ArrayObject([(int) $r => 'x']);
set_error_handler(function ($errno, $errstr) {
    echo $errstr, "\n";
    $GLOBALS['a']->exchangeArray([]);
});
var_dump(isset($a[$r]));

echo "read with the storage replaced by the error handler:\n";
$a = new ArrayObject([(int) $r => 'x']);
var_dump($a[$r] ?? 'missing');
?>
--EXPECTF--
unset() with the object released by the error handler:
Resource ID#%d used as offset, casting to integer (%d)
NULL
isset() with the object released by the error handler:
Resource ID#%d used as offset, casting to integer (%d)
bool(false)
NULL
empty() with the object released by the error handler:
Resource ID#%d used as offset, casting to integer (%d)
bool(true)
NULL
isset() with the storage replaced by the error handler:
Resource ID#%d used as offset, casting to integer (%d)
bool(false)
read with the storage replaced by the error handler:
Resource ID#%d used as offset, casting to integer (%d)
string(7) "missing"
