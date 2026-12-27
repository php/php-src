--TEST--
JIT: array_map callback stays weak under strict_types
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=function
opcache.jit_buffer_size=64M
--EXTENSIONS--
opcache
--FILE--
<?php
require __DIR__ . '/callback_builtin_strict.inc';
?>
--EXPECT--
array(2) {
  [0]=>
  int(1)
  [1]=>
  int(2)
}
