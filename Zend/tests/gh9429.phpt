--TEST--
GH-9429 (array_key_exists() on $GLOBALS must not copy the symbol table)
--FILE--
<?php
$a = 1;
$n = null;
${'1'} = 'one';
${'01'} = 'zero-one';
$unset = 1;
unset($unset);

function check($key) {
    return array_key_exists($key, $GLOBALS);
}

function test($label, $key) {
    $fast = check($key);
    $copy = $GLOBALS;
    $slow = array_key_exists($key, $copy);
    echo $label, ': ', var_export($fast, true), $fast === $slow ? '' : ' MISMATCH', "\n";
}

test('existing', 'a');
test('null value', 'n');
test('missing', 'missing');
test('unset', 'unset');
test('int key', 1);
test('numeric string key', '1');
test('non-canonical numeric', '01');
test('missing int', 2);
test('bool key', true);
test('float key', 1.0);

// Global-scope call (CVs are INDIRECT in the symbol table)
var_dump(array_key_exists('a', $GLOBALS));
var_dump(array_key_exists('unset', $GLOBALS));

// Smart branch
if (array_key_exists('a', $GLOBALS)) {
    echo "branch ok\n";
}

// Variable added later is visible
function add() { $GLOBALS['later'] = null; }
var_dump(check('later'));
add();
var_dump(check('later'));

try {
    check([]);
} catch (TypeError $e) {
    echo $e->getMessage(), "\n";
}
?>
--EXPECT--
existing: true
null value: true
missing: false
unset: false
int key: true
numeric string key: true
non-canonical numeric: true
missing int: false
bool key: true
float key: true
bool(true)
bool(false)
branch ok
bool(false)
bool(true)
Cannot access offset of type array on array
