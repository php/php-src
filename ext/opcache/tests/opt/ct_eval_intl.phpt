--TEST--
Compile-time evaluation of intl_is_failure() and intl_error_name()
--EXTENSIONS--
opcache
intl
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.optimization_level=-1
opcache.opt_debug_level=0x20000
zend_test.observer.enabled=0
--FILE--
<?php
var_dump(
    intl_is_failure(U_USING_FALLBACK_WARNING),
    intl_is_failure(U_ILLEGAL_ARGUMENT_ERROR),
    intl_error_name(U_ILLEGAL_ARGUMENT_ERROR),
);
?>
--EXPECTF--
$_main:
     ; (lines=6, args=0, vars=0, tmps=0)
     ; (after optimizer)
     ; %sct_eval_intl.php:1-8
0000 INIT_FCALL 3 %d string("var_dump")
0001 SEND_VAL bool(false) 1
0002 SEND_VAL bool(true) 2
0003 SEND_VAL string("U_ILLEGAL_ARGUMENT_ERROR") 3
0004 DO_ICALL
0005 RETURN int(1)
bool(false)
bool(true)
string(24) "U_ILLEGAL_ARGUMENT_ERROR"
