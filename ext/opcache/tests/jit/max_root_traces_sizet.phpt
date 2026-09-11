--TEST--
JIT: opcache.jit_max_root_traces beyond size_t is rejected on narrow size_t
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.jit_max_root_traces=4294967296
--EXTENSIONS--
opcache
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip size_t is not narrower than zend_long on this platform");
}
if (ini_get("opcache.jit_max_root_traces") === false) {
    die("skip JIT is not built");
}
?>
--FILE--
<?php
/* 2**32 truncated to size_t used to size the root traces buffer with 0 traces */
var_dump(ini_get("opcache.jit_max_root_traces"));
?>
--EXPECTF--
Warning: Invalid "opcache.jit_max_root_traces" setting. Should be between 1 and %d in Unknown on line 0
string(4) "1024"
