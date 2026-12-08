--TEST--
Hard memory limit exceeded before a function saved its opline must not read a stale opline
--SKIPIF--
<?php
if (getenv("USE_ZEND_ALLOC") === "0") die("skip Zend MM disabled");
if (PHP_INT_SIZE != 8) die("skip the VM stack layout below assumes 64-bit");
?>
--INI--
memory_limit=32M
--FILE--
<?php
function f($a) {
    return $a . $a;
}

// The concatenation exceeds twice the limit
$a = str_repeat('a', 24 * 1024 * 1024);

// The 4th argument lands in the VM stack slot later used as EX(opline) of f()
$bogus_opline = 1;
$unused = max(0, 0, 0, $bogus_opline);
$unused = max(0, 0, f($a));
?>
--EXPECTF--
Hard memory limit of %d bytes exhausted %S(tried to allocate %d bytes) in %s on line %r(2|3)%r

Termsig=9
