--TEST--
JIT: inline bool, hole and overflow callback builtins (tracing)
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
opcache.jit_buffer_size=64M
opcache.jit_hot_loop=1
opcache.jit_hot_func=1
opcache.jit_hot_return=1
opcache.jit_hot_side_exit=1
--EXTENSIONS--
opcache
--FILE--
<?php
require __DIR__ . '/callback_builtin_004.inc';
?>
--EXPECT--
array(4) {
  [0]=>
  bool(true)
  [1]=>
  bool(false)
  [2]=>
  bool(false)
  [3]=>
  bool(true)
}
array(4) {
  [0]=>
  bool(true)
  [1]=>
  bool(false)
  [2]=>
  bool(false)
  [3]=>
  bool(true)
}
array(4) {
  [0]=>
  bool(false)
  [1]=>
  bool(true)
  [2]=>
  bool(false)
  [3]=>
  bool(false)
}
array(4) {
  [0]=>
  bool(true)
  [1]=>
  bool(false)
  [2]=>
  bool(true)
  [3]=>
  bool(true)
}
array(2) {
  [0]=>
  bool(true)
  [2]=>
  bool(true)
}
array(3) {
  ["a"]=>
  bool(true)
  ["b"]=>
  bool(false)
  ["c"]=>
  bool(false)
}
array(3) {
  [0]=>
  int(1)
  [2]=>
  int(2)
  [4]=>
  int(3)
}
array(0) {
}
bool(true)
int(2)
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
}
array(4) {
  [0]=>
  bool(true)
  [1]=>
  bool(false)
  [2]=>
  bool(false)
  [3]=>
  bool(true)
}
array(4) {
  [0]=>
  bool(true)
  [1]=>
  bool(false)
  [2]=>
  bool(false)
  [3]=>
  bool(true)
}
array(4) {
  [0]=>
  bool(false)
  [1]=>
  bool(true)
  [2]=>
  bool(false)
  [3]=>
  bool(false)
}
array(4) {
  [0]=>
  bool(true)
  [1]=>
  bool(false)
  [2]=>
  bool(true)
  [3]=>
  bool(true)
}
array(2) {
  [0]=>
  bool(true)
  [2]=>
  bool(true)
}
array(3) {
  ["a"]=>
  bool(true)
  ["b"]=>
  bool(false)
  ["c"]=>
  bool(false)
}
array(3) {
  [0]=>
  int(1)
  [2]=>
  int(2)
  [4]=>
  int(3)
}
array(0) {
}
bool(true)
int(2)
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
}
array(4) {
  [0]=>
  bool(true)
  [1]=>
  bool(false)
  [2]=>
  bool(false)
  [3]=>
  bool(true)
}
array(4) {
  [0]=>
  bool(true)
  [1]=>
  bool(false)
  [2]=>
  bool(false)
  [3]=>
  bool(true)
}
array(4) {
  [0]=>
  bool(false)
  [1]=>
  bool(true)
  [2]=>
  bool(false)
  [3]=>
  bool(false)
}
array(4) {
  [0]=>
  bool(true)
  [1]=>
  bool(false)
  [2]=>
  bool(true)
  [3]=>
  bool(true)
}
array(2) {
  [0]=>
  bool(true)
  [2]=>
  bool(true)
}
array(3) {
  ["a"]=>
  bool(true)
  ["b"]=>
  bool(false)
  ["c"]=>
  bool(false)
}
array(3) {
  [0]=>
  int(1)
  [2]=>
  int(2)
  [4]=>
  int(3)
}
array(0) {
}
bool(true)
int(2)
array(3) {
  [0]=>
  int(1)
  [1]=>
  int(2)
  [2]=>
  int(3)
}
int(3)
bool(true)
