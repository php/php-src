--TEST--
Memory limit exceeded before a function saved its opline must not read a stale opline
--SKIPIF--
<?php
if (getenv("USE_ZEND_ALLOC") === "0") die("skip Zend MM disabled");
if (PHP_INT_SIZE != 8) die("skip the VM stack layout below assumes 64-bit");
?>
--INI--
memory_limit=8M
--FILE--
<?php
function f($a, $b) {
    // CONCAT allocates the result before saving the opline
    return $a . $b;
}

$a = str_repeat('a', 2 * 1024 * 1024);
$b = 'b';
// Leave ~1M below the limit so the concatenation exceeds it
$ballast = str_repeat('x', 8 * 1024 * 1024 - memory_get_usage(true) - 1024 * 1024);

// The 4th argument lands in the VM stack slot later used as EX(opline) of f()
$bogus_opline = 1;
$unused = max(0, 0, 0, $bogus_opline);
$unused = max(0, 0, f($a, $b));
?>
--EXPECTF--
Fatal error: Allowed memory size of %d bytes exhausted%S(tried to allocate %d bytes) in %s on line %r(2|4)%r
