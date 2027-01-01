--TEST--
Stepping after an unwinding fatal error was reported does not crash
--SKIPIF--
<?php
/* Can not use --EXTENSIONS-- and --PHPDBG-- at the same time */
if (!extension_loaded('zend_test')) die('skip zend_test extension required');
?>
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
prompt>%w
Fatal error: test error in %s on line 4
%Aprompt> 3
prompt>
