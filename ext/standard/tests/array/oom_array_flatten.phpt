--TEST--
array_flatten() does not reach the hard memory limit
--INI--
memory_limit=8M
--FILE--
<?php
$input = array_fill(0, 1000, array_fill(0, 1000, 0));
array_flatten($input);
echo "not reached\n";
?>
--EXPECTF--
Fatal error: Allowed memory size of %d bytes exhausted %S(tried to allocate %d bytes) in %s on line %d
