--TEST--
Read filter cannot be added when its onCreate() leaves a fiber suspended in the read operation
--FILE--
<?php
class SuspendingWrapper {
    public $context;
    private int $reads = 0;

    public function stream_open($path, $mode, $options, &$opened_path) {
        return true;
    }

    public function stream_read($count) {
        if (++$this->reads === 1) {
            return 'abc';
        }
        Fiber::suspend();
        return "def\n";
    }

    public function stream_eof() {
        return $this->reads > 1;
    }
}

class StartingFilter extends php_user_filter {
    public function onCreate(): bool {
        $GLOBALS['fiber']->start();
        return true;
    }
}

stream_wrapper_register('suspending', SuspendingWrapper::class);
stream_filter_register('starting', StartingFilter::class);

/* "abc" is in the read buffer when the fiber is suspended. */
$fp = fopen('suspending://', 'r');
$fiber = new Fiber(fn() => stream_get_line($fp, 8192, "\n"));
var_dump(stream_filter_append($fp, 'starting', STREAM_FILTER_READ));
$fiber->resume();
var_dump($fiber->getReturn());
?>
--EXPECTF--
Warning: stream_filter_append(): Cannot add a read filter while the stream is being read in %s on line %d
bool(false)
string(6) "abcdef"
