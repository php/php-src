--TEST--
zend_optimizer_replace_by_const(): operand updates that modify the propagated value
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
--FILE--
<?php
// PHP 8.5+ warns when destructuring scalars
error_reporting(E_ALL & ~E_WARNING);
function foo() {
    return "foo";
}
function array_key($v) {
    return [([$a] = (string) 12345) => $v];
}
function concat_op1($v) {
    return ([$a] = (int) 12345.5) . $v;
}
function concat_op2($v) {
    return $v . ([$a] = (int) 12345.5);
}
function call() {
    return ([$a] = (string) "\\foo")();
}
var_dump(array_key("test"));
var_dump(concat_op1("x"));
var_dump(concat_op2("x"));
var_dump(call());
?>
--EXPECT--
array(1) {
  [12345]=>
  string(4) "test"
}
string(6) "12345x"
string(6) "x12345"
string(3) "foo"
