--TEST--
GH-26543: JIT: final method inherited from the parent, interface added by the child
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit_buffer_size=64M
--FILE--
<?php
interface I
{
    public function m(): int;
}

abstract class A
{
    final public function register(): int
    {
        return $this->m();
    }

    final public function m(): int
    {
        return (new ArrayObject([1]))->count();
    }
}

final class C extends A implements I
{
}

$sum = 0;
for ($i = 0; $i < 200; $i++) {
    $sum += (new C())->register();
}
echo "ok $sum\n";
?>
--EXPECT--
ok 200
