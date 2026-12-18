--TEST--
Register Alloction 024: Array operations on an aliased CV with a register operand
--INI--
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
opcache.jit_hot_func=1
--EXTENSIONS--
opcache
--FILE--
<?php
function assign_dim_value($q = null) {
	$q = array_merge([], [0 => 1]);
	$q['a'] = isset($q['x']) ? 1 : 0;
	compact('q');
	return $q;
}
function assign_dim_key($q = null) {
	$q = array_merge([], [0 => 1]);
	$q[isset($q['x']) ? 1 : 0] = 2;
	compact('q');
	return $q;
}
function assign_dim_op($q = null) {
	$q = array_merge([], ['a' => 1]);
	$q['a'] += isset($q['x']) ? 1 : 0;
	compact('q');
	return $q;
}
function fetch_dim_w($q = null) {
	$q = array_merge([], [0 => [1]]);
	$q[isset($q['x']) ? 1 : 0][] = 2;
	compact('q');
	return $q;
}
function fetch_dim_r($q = null) {
	$q = array_merge([], [0 => 1]);
	$r = $q[isset($q['x']) ? 1 : 0];
	compact('q');
	return $r;
}
function fetch_dim_is($q = null) {
	$q = array_merge([], [0 => 1]);
	$r = $q[isset($q['x']) ? 1 : 0] ?? 2;
	compact('q');
	return $r;
}
function isset_dim($q = null) {
	$q = array_merge([], [0 => 1]);
	$r = isset($q[isset($q['x']) ? 1 : 0]);
	compact('q');
	return $r;
}
var_dump(assign_dim_value());
var_dump(assign_dim_key());
var_dump(assign_dim_op());
var_dump(fetch_dim_w());
var_dump(fetch_dim_r());
var_dump(fetch_dim_is());
var_dump(isset_dim());
?>
--EXPECT--
array(2) {
  [0]=>
  int(1)
  ["a"]=>
  int(0)
}
array(1) {
  [0]=>
  int(2)
}
array(1) {
  ["a"]=>
  int(1)
}
array(1) {
  [0]=>
  array(2) {
    [0]=>
    int(1)
    [1]=>
    int(2)
  }
}
int(1)
int(1)
bool(true)
