--TEST--
GH-25710 (Internal backed enum of a dl()-loaded extension corrupts the heap with opcache)
--SKIPIF--
<?php include __DIR__ . "/skip.inc"; ?>
--EXTENSIONS--
opcache
--INI--
enable_dl=1
opcache.enable_cli=1
--FILE--
<?php
dl(PHP_OS_FAMILY === 'Windows' ? 'php_dl_test.dll' : 'dl_test.so');

var_dump(DlTestBackedEnum::from('foo'));
var_dump(DlTestBackedEnum::tryFrom('bar'));
var_dump(DlTestBackedEnum::tryFrom('baz'));
var_dump(DlTestBackedEnum::Bar->name, DlTestBackedEnum::Bar->value);
var_dump(DlTestBackedEnum::cases());
?>
--EXPECT--
enum(DlTestBackedEnum::Foo)
enum(DlTestBackedEnum::Bar)
NULL
string(3) "Bar"
string(3) "bar"
array(2) {
  [0]=>
  enum(DlTestBackedEnum::Foo)
  [1]=>
  enum(DlTestBackedEnum::Bar)
}
