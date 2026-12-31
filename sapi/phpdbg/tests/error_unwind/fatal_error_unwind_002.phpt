--TEST--
Stepping after an unwinding fatal error was logged does not crash
--SKIPIF--
<?php
if (!extension_loaded('zend_test')) die('skip zend_test extension required');
?>
--INI--
log_errors=1
--PHPDBG--
r
c
next
ev 1 + 2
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
prompt> [PHP Fatal error:  test error in %s on line 4]
%Aprompt> 3
prompt>
