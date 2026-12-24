--TEST--
Test ReflectionProperty::setRawValueWithoutLazyInitialization() and skipLazyInitialization() errors
--FILE--
<?php

#[AllowDynamicProperties]
class Demo {
    public static $myStatic;

    public bool $myVirtual {
        get => true;
    }
}

function test(object $obj, string $propertyName) {
    $r = new ReflectionProperty($obj, $propertyName);
    try {
        $r->setRawValueWithoutLazyInitialization($obj, true);
    } catch (Throwable $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }
    try {
        $r->skipLazyInitialization($obj);
    } catch (Throwable $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }

    echo "\n";
}

$obj = new Demo();
test($obj, 'myStatic');
test($obj, 'myVirtual');

$obj->myDynamic = true;
test($obj, 'myDynamic');

$obj = new ReflectionClass(Demo::class);
test($obj, 'name');

?>
--EXPECT--
ReflectionException: Cannot use setRawValueWithoutLazyInitialization() on static property Demo::$myStatic
ReflectionException: Cannot use skipLazyInitialization() on static property Demo::$myStatic

ReflectionException: Property Demo::$myVirtual has no backing value and cannot be used with setRawValueWithoutLazyInitialization()
ReflectionException: Property Demo::$myVirtual has no backing value and cannot be used with skipLazyInitialization()

ReflectionException: Cannot use setRawValueWithoutLazyInitialization() on dynamic property Demo::$myDynamic
ReflectionException: Cannot use skipLazyInitialization() on dynamic property Demo::$myDynamic

ReflectionException: Cannot use setRawValueWithoutLazyInitialization() on internal class ReflectionClass
ReflectionException: Cannot use skipLazyInitialization() on internal class ReflectionClass
