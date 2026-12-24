--TEST--
GH-26389 (Function JIT doesn't destroy the unused result of a get hook)
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=function
opcache.jit_buffer_size=64M
--FILE--
<?php
class D { function __construct(public string $n) {} public function __destruct() { echo "dtor $this->n\n"; } }
class Base {
    public ?D $d = null;
    public function sub() { $this->d; echo "after sub\n"; }
    public function undeclared() { $this->u; echo "after undeclared\n"; }
}
class Child extends Base {
    public ?D $d { get => new D('sub'); }
    public D $u { get => new D('undeclared'); }
}
final class P {
    public D $d { get => new D('own'); }
    public ?D $plain = null;
    public function own() { $this->d; echo "after own\n"; }
    public function dynamic($n) { $this->$n; echo "after dynamic\n"; }
    public function isset() { $this->d ?? null; echo "after isset\n"; }
}
function outside() { $p = new P; $p->d; echo "after outside\n"; }
$c = new Child; $c->sub(); $c->undeclared();
$p = new P; $p->own(); $p->dynamic('d'); $p->isset(); outside();
echo "end\n";
?>
--EXPECT--
dtor sub
after sub
dtor undeclared
after undeclared
dtor own
after own
dtor own
after dynamic
dtor own
after isset
dtor own
after outside
end
