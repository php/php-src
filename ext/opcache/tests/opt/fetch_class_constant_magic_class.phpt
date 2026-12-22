--TEST--
Magic "class" constant must not be propagated into FETCH_CLASS_CONSTANT
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
--FILE--
<?php
// PHP 8.5+ warns when destructuring scalars
error_reporting(E_ALL & ~E_WARNING);
class Demo {
    const FOO = 1;

    static function test() {
        var_dump(static::{(string) "class"});
        var_dump(static::{[$x] = (string) "CLASS"});
        var_dump(static::{(string) "FOO"});
    }
}
class Child extends Demo {
    const FOO = 2;
}
function plain() {
    return Demo::{(string) "class"};
}
function list_assign() {
    return Demo::{[$x] = (string) "class"};
}
var_dump(plain());
var_dump(list_assign());
Demo::test();
Child::test();
?>
--EXPECT--
string(4) "Demo"
string(4) "Demo"
string(4) "Demo"
string(4) "Demo"
int(1)
string(5) "Child"
string(5) "Child"
int(2)
