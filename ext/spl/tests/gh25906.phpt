--TEST--
GH-25906: SplHeap::next() destroys the top element before the comparisons that reorder the heap
--FILE--
<?php
class Elem {
    public static ?SplHeap $heap = null;

    public function __construct(public int $v) {}

    public function __destruct() {
        if ($this->v !== 1) {
            return;
        }
        echo "destroy 1\n";
        if (self::$heap) {
            $heap = self::$heap;
            self::$heap = null;
            $heap->insert(new Elem(0));
            echo "inserted from destructor, count ", count($heap), "\n";
        }
    }
}

class Heap extends SplMinHeap {
    public ?Closure $hook = null;

    protected function compare($a, $b): int {
        if ($this->hook) {
            $hook = $this->hook;
            $this->hook = null;
            $hook($this);
        }
        return $b->v <=> $a->v;
    }
}

class Queue extends SplPriorityQueue {
    public ?Closure $hook = null;

    public function compare($a, $b): int {
        if ($this->hook) {
            $hook = $this->hook;
            $this->hook = null;
            $hook($this);
        }
        return $a <=> $b;
    }
}

class Str {
    public static ?SplHeap $heap = null;

    public function __toString(): string {
        if (self::$heap) {
            $heap = self::$heap;
            self::$heap = null;
            echo "top() in __toString(): ", $heap->top(), "\n";
        }
        return "b";
    }
}

function make(): Heap {
    $heap = new Heap;
    foreach ([3, 1, 4, 5, 2] as $v) {
        $heap->insert(new Elem($v));
    }
    return $heap;
}

echo "top() in compare():\n";
$heap = make();
$heap->hook = function ($heap) { echo "top ", $heap->top()->v, "\n"; };
$heap->next();
echo "new top ", $heap->top()->v, "\n";

echo "\nforeach:\n";
$heap = make();
$heap->hook = function ($heap) { echo "top ", $heap->top()->v, "\n"; };
foreach ($heap as $elem) {
    echo "current ", $elem->v, "\n";
    unset($elem);
}

echo "\nSplPriorityQueue::next():\n";
$queue = new Queue;
foreach ([3, 1, 4, 5, 2] as $v) {
    $queue->insert("p$v", $v);
}
$queue->hook = function ($queue) { echo "top ", $queue->top(), "\n"; };
$queue->next();
echo "new top ", $queue->top(), "\n";

echo "\nSplMinHeap without a subclass:\n";
$heap = new SplMinHeap;
foreach (["a", "c", "d", "e"] as $v) {
    $heap->insert(str_repeat($v, 3));
}
$heap->insert(new Str);
Str::$heap = $heap;
$heap->next();
echo "new top ", $heap->top(), "\n";

echo "\nheap is usable in the destructor of the removed element:\n";
$heap = make();
Elem::$heap = $heap;
$heap->next();
echo "new top ", $heap->top()->v, ", count ", count($heap), "\n";
?>
--EXPECT--
top() in compare():
top 1
destroy 1
new top 2

foreach:
current 1
top 1
destroy 1
current 2
current 3
current 4
current 5

SplPriorityQueue::next():
top p5
new top p4

SplMinHeap without a subclass:
top() in __toString(): aaa
new top b

heap is usable in the destructor of the removed element:
destroy 1
inserted from destructor, count 5
new top 0, count 5
