--TEST--
SCCP must keep runtime deprecations for ASSIGN_DIM with null key and false autovivification
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.jit=0
--EXTENSIONS--
opcache
--FILE--
<?php
set_error_handler(function($no, $str) { echo "H:$str\n"; return true; });
function f1() { $a = []; $q = $a; $q[null] = 99; return $a === $q; }
function f2() { $a = []; $a[null] = 'v'; return $a; }
function f3() { $s = false; $s[null] = 'v'; return $s; }
function f4() { $s = false; $s[0] = 'v'; return $s; }
function f5() { $s = false; $s[] = 'v'; return $s; }
var_dump(f1());
var_dump(f2());
var_dump(f3());
var_dump(f4());
var_dump(f5());
--EXPECTF--
H:Using null as an array offset is deprecated, use an empty string instead
bool(false)
H:Using null as an array offset is deprecated, use an empty string instead
array(1) {
  [""]=>
  string(1) "v"
}
H:Automatic conversion of false to array is deprecated
H:Using null as an array offset is deprecated, use an empty string instead
array(1) {
  [""]=>
  string(1) "v"
}
H:Automatic conversion of false to array is deprecated
array(1) {
  [0]=>
  string(1) "v"
}
H:Automatic conversion of false to array is deprecated
array(1) {
  [0]=>
  string(1) "v"
}
