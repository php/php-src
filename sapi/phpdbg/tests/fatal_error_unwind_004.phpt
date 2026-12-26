--TEST--
Running again after an unwinding fatal error starts from a clean request
--SKIPIF--
<?php
if (!extension_loaded('zend_test')) die('skip zend_test extension required');
?>
--PHPDBG--
r
c
r
c
q
--FILE--
<?php

/* Emits a warning if the second run reuses the request of the first one */
define('FOO', 1);

function f() {
    zend_test_error_unwind(E_ERROR, 'test error');
}

f();
echo "Not reached\n";
--EXPECTF--
[Successful compilation of %s]
prompt> [Uncaught FatalError in %s on line 7: test error]
>00007:     zend_test_error_unwind(E_ERROR, 'test error');
 00008: }
 00009:%w
prompt>%w
Fatal error: test error in %s on line 7
[Script ended normally]
prompt> [Uncaught FatalError in %s on line 7: test error]
>00007:     zend_test_error_unwind(E_ERROR, 'test error');
 00008: }
 00009:%w
prompt>%w
Fatal error: test error in %s on line 7
[Script ended normally]
prompt>
