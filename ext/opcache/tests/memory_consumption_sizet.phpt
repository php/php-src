--TEST--
opcache.memory_consumption beyond size_t on narrow size_t
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.memory_consumption=4097
--EXTENSIONS--
opcache
--SKIPIF--
<?php
if (PHP_SYS_SIZE >= PHP_INT_SIZE) {
    die("skip size_t is not narrower than zend_long on this platform");
}
/* The fatal error exits during startup, leaving everything allocated so far unfreed */
if (getenv('SKIP_ASAN')) die('xleak Leaks memory with ASAN');
?>
--FILE--
<?php
/* 4097M truncated to size_t used to allocate 1M of shared memory */
echo "unreachable\n";
?>
--EXPECTF--
%sFatal Error Unable to allocate shared memory segment of 4294967295 bytes: %s
