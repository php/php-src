--TEST--
SCCP preserves property visibility, type conversion and writes with unknown names
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
--FILE--
<?php
class Box {
    public $value;
    private $hidden;
}
class TypedBox {
    public int $value;
}

function overwrite($name) {
    $box = new Box;
    $box->value = 1;
    $box->$name = 2;
    return $box->value;
}

function inaccessible() {
    $box = new Box;
    $box->hidden = 42;
    return $box->hidden;
}

function undeclared() {
    $box = new Box;
    $box->missing = 42;
    return $box->missing;
}

function converted() {
    $box = new TypedBox;
    $box->value = '42';
    return $box->value;
}

var_dump(overwrite('value'));
try {
    inaccessible();
} catch (Error $e) {
    echo $e->getMessage(), "\n";
}
var_dump(converted());
var_dump(undeclared());
?>
--EXPECTF--
int(2)
Cannot access private property Box::$hidden
int(42)

Deprecated: Creation of dynamic property Box::$missing is deprecated in %s on line %d
int(42)
