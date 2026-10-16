<?php
if ($_GET['v'] === '1') {
    class P {}
    final class A {
        use T;
        public int $x = 1;
    }
} else {
    class P { public int $pad = -1; }
    final class A {
        use T;
        public int $pad = -1;
        public int $x = 1;
    }
}

trait T {
    public function fromTrait(A $a) { return $a->x; }
}

final class B extends P {
    public int $x = 1;
    public static function sum(B $b) {
        $sum = 0;
        for ($i = 0; $i < 300; $i++) {
            $sum += $b->x;
        }
        return $sum;
    }
}

function from_function(A $a) { return $a->x; }

function run(A $a) {
    $function = $trait = $closure = 0;
    $fn = Closure::bind(static function (A $a) { return $a->x; }, null, A::class);
    for ($i = 0; $i < 300; $i++) {
        $function += from_function($a);
        $trait += $a->fromTrait($a);
        $closure += $fn($a);
    }
    return "function: $function, trait: $trait, closure: $closure";
}

echo run(new A), ', parent: ', B::sum(new B), "\n";
