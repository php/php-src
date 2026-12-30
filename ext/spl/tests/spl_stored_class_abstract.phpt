--TEST--
SPL rejects abstract classes where a class to instantiate is set
--FILE--
<?php
abstract class AbstractIterator extends ArrayIterator {}
abstract class AbstractFileObject extends SplFileObject {}
abstract class AbstractFileInfo extends SplFileInfo {}

function test(callable $fn): void {
    try {
        $fn();
        echo "no exception", PHP_EOL;
    } catch (Throwable $e) {
        echo $e::class, ": ", $e->getMessage(), PHP_EOL;
    }
}

test(fn() => new ArrayObject([1], 0, "AbstractIterator"));

$ao = new ArrayObject([1]);
test(fn() => $ao->setIteratorClass("AbstractIterator"));
var_dump($ao->getIteratorClass());

test(fn() => unserialize('O:11:"ArrayObject":4:{i:0;i:0;i:1;a:0:{}i:2;a:0:{}i:3;s:16:"AbstractIterator";}'));

$info = new SplFileInfo(__FILE__);
test(fn() => $info->setFileClass("AbstractFileObject"));
test(fn() => $info->setInfoClass("AbstractFileInfo"));
test(fn() => $info->getFileInfo("AbstractFileInfo"));
test(fn() => $info->getPathInfo("AbstractFileInfo"));
var_dump($info->openFile()::class, $info->getFileInfo()::class, $info->getPathInfo(null)::class);

$it = new FilesystemIterator(__DIR__);
test(fn() => $it->setInfoClass("AbstractFileInfo"));
var_dump($it->current()::class);
?>
--EXPECT--
ValueError: ArrayObject::__construct(): Argument #3 ($iteratorClass) must be a concrete class
ValueError: ArrayObject::setIteratorClass(): Argument #1 ($iteratorClass) must be a concrete class
string(13) "ArrayIterator"
UnexpectedValueException: Cannot deserialize ArrayObject with iterator class 'AbstractIterator'; this class is not a concrete class
ValueError: SplFileInfo::setFileClass(): Argument #1 ($class) must be a concrete class
ValueError: SplFileInfo::setInfoClass(): Argument #1 ($class) must be a concrete class
ValueError: SplFileInfo::getFileInfo(): Argument #1 ($class) must be a concrete class
ValueError: SplFileInfo::getPathInfo(): Argument #1 ($class) must be a concrete class
string(13) "SplFileObject"
string(11) "SplFileInfo"
string(11) "SplFileInfo"
ValueError: SplFileInfo::setInfoClass(): Argument #1 ($class) must be a concrete class
string(11) "SplFileInfo"
