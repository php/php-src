--TEST--
The request is cleaned up after an unwinding fatal error
--SKIPIF--
<?php
if (!extension_loaded('zend_test')) die('skip zend_test extension required');
?>
--PHPDBG--
r
c
info error
q
--FILE--
<?php

function f() {
    zend_test_error_unwind(E_ERROR, 'test error');
}

f();
echo "Not reached\n";
--EXPECTF--
[Successful compilation of %s]
prompt> [Uncaught FatalError in %s on line 4: test error]
>00004:     zend_test_error_unwind(E_ERROR, 'test error');
 00005: }
 00006:%w
prompt>%w
Fatal error: test error in %s on line 4
[Script ended normally]
prompt> [No error found!]
prompt>
