--TEST--
Pipe operator with aliased or leading-backslash assert()
--INI--
zend.assertions=1
--FILE--
<?php

namespace {
    use function assert as a;
    use function ASSERT as A2;

    var_dump(true |> a(...));
    var_dump(true |> A2(...));
    var_dump(true |> '\assert'(...));

    try {
        false |> a(...);
    } catch (AssertionError $e) {
        echo $e::class, ": '", $e->getMessage(), "'\n";
    }

    try {
        false |> '\assert'(...);
    } catch (AssertionError $e) {
        echo $e::class, ": '", $e->getMessage(), "'\n";
    }
}

namespace Foo {
    use function assert as a;

    var_dump(true |> a(...));

    try {
        false |> a(...);
    } catch (\AssertionError $e) {
        echo $e::class, ": '", $e->getMessage(), "'\n";
    }
}

?>
--EXPECT--
bool(true)
bool(true)
bool(true)
AssertionError: ''
AssertionError: ''
bool(true)
AssertionError: ''
