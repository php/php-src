--TEST--
array_flatten() does not reach the hard memory limit when the input has no nested array
--SKIPIF--
<?php
if (getenv("USE_ZEND_ALLOC") === "0" && getenv("USE_TRACKED_ALLOC") !== "1") {
    die("skip Zend MM disabled");
}
?>
--INI--
memory_limit=15M
memory_hard_limit_percent=100
--FILE--
<?php
/* The input has a hole, so the function cannot return the input itself. The
 * input uses 8 MB, and the result needs 8 MB more. With
 * memory_hard_limit_percent=100, an allocation that cannot fail stops the
 * process and gives no fatal error message. */
$input = array_fill(0, 1 << 19, 0);
unset($input[0]);
echo "input ready\n";
array_flatten($input);
echo "not reached\n";
?>
--EXPECTF--
input ready

Fatal error: Allowed memory size of %d bytes exhausted %S(tried to allocate %d bytes) in %s on line %d
