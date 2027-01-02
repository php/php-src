--TEST--
UAF on EG(current_execute_data) during SCCP compile-time evaluation
--EXTENSIONS--
opcache
zend_test
--ENV--
USE_ZEND_ALLOC=0
--SKIPIF--
<?php
if (getenv("ZEND_MM_DEBUG")) {
    die("skip zend_test.observe_opline_in_zendmm not compatible with ZEND_MM_DEBUG");
}
?>
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.optimization_level=-1
zend_test.observe_opline_in_zendmm=1
--FILE--
<?php
function test_sccp(): string {
    $s = "ab";
    return str_repeat($s, 3);
}

var_dump(test_sccp());
echo "Done.\n";
?>
--EXPECT--
string(6) "ababab"
Done.
