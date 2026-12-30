<?php

/**
 * @generate-class-entries
 * @undocumentable
 */

function dl_test_test1(): void {}

function dl_test_test2(string $str = ""): string {}

/**
 * @frameless-function {"arity": 1}
 */
function dl_test_frameless(int $value): int {}

class DlTest {
    public function test(string $str = ""): string {}
}

class DlTestSuperClass {
    public int $a;
    public int $temporary = 0;
    public function test(string $str = ""): string {}
}

class DlTestSubClass extends DlTestSuperClass {
}

/** @alias DlTestClassAlias */
class DlTestAliasedClass {
}

enum DlTestBackedEnum: string {
    case Foo = "foo";
    case Bar = "bar";
}
