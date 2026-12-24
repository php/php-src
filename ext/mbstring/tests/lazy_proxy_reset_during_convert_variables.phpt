--TEST--
mb_convert_variables() of a lazy proxy that is reset by a nested initializer during the walk
--EXTENSIONS--
mbstring
--FILE--
<?php

class Plain
{
    public $first;
    public $second;
    public $third;
}

function reset_proxy(object $object)
{
    global $fill;

    $class = $object::class;
    if (new ReflectionClass($class)->isUninitializedLazyObject($object)) {
        return;
    }
    new ReflectionClass($class)->resetAsLazyProxy($object, fn() => new $class);

    // Reuse the memory of the released instance
    for ($i = 0; $i < 100; $i++) {
        $fill[] = new $class;
    }
}

$proxy = new ReflectionClass(Plain::class)->newLazyProxy(
    function ($proxy) {
        $object = new Plain;
        $object->first = new ReflectionClass(Plain::class)->newLazyGhost(
            function ($ghost) use ($proxy) {
                reset_proxy($proxy);
                $ghost->first = "\xe9";
                $ghost->second = "\xe9";
                $ghost->third = "\xe9";
            });
        $object->second = "\xe9";
        $object->third = ["\xe9"];
        return $object;
    });
$walked = $proxy;
var_dump(mb_convert_variables('UTF-8', 'ISO-8859-1', $proxy));
var_dump(new ReflectionClass(Plain::class)->isUninitializedLazyObject($walked));

// An instance that refers back to its proxy is released by the reset, not held
class SelfReferencing
{
    public $proxy;
    public $text;

    public function __destruct()
    {
        echo "destruct\n";
    }
}

$proxy = new ReflectionClass(SelfReferencing::class)->newLazyProxy(
    function ($proxy) {
        $object = new SelfReferencing;
        $object->proxy = $proxy;
        $object->text = "\xe9";
        return $object;
    });
$walked = $proxy;
var_dump(mb_convert_variables('UTF-8', 'ISO-8859-1', $proxy));
new ReflectionClass(SelfReferencing::class)->resetAsLazyProxy($walked, fn() => new SelfReferencing);
echo "after reset\n";

?>
--EXPECTF--
Deprecated: mb_convert_variables(): Passing an object for argument #3 $vars to mb_convert_variables() is deprecated, call get_object_vars() first instead in %s on line %d

Deprecated: mb_convert_variables(): Passing an object for argument #3 $vars to mb_convert_variables() is deprecated, call get_object_vars() first instead in %s on line %d
string(10) "ISO-8859-1"
bool(true)

Deprecated: mb_convert_variables(): Passing an object for argument #3 $vars to mb_convert_variables() is deprecated, call get_object_vars() first instead in %s on line %d

Deprecated: mb_convert_variables(): Passing an object for argument #3 $vars to mb_convert_variables() is deprecated, call get_object_vars() first instead in %s on line %d

Warning: mb_convert_variables(): Cannot handle recursive references in %s on line %d
bool(false)
destruct
after reset
