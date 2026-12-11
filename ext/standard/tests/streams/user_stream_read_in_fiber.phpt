--TEST--
Stream cannot be read while a fiber is suspended in its read operation
--FILE--
<?php
class SuspendingWrapper {
    public $context;
    private bool $eof = false;

    public function stream_open($path, $mode, $options, &$opened_path) {
        return true;
    }

    public function stream_read($count) {
        if (!Fiber::getCurrent()) {
            return 'main';
        }
        Fiber::suspend();
        $this->eof = true;
        return 'fiber';
    }

    public function stream_eof() {
        return $this->eof;
    }
}

class StartingFilter extends php_user_filter {
    public function filter($in, $out, &$consumed, bool $closing): int {
        while ($bucket = stream_bucket_make_writeable($in)) {
            $consumed += $bucket->datalen;
            stream_bucket_append($out, $bucket);
        }
        if (!Fiber::getCurrent() && !$GLOBALS['fiber']->isStarted()) {
            $GLOBALS['fiber']->start();
        }
        return PSFS_PASS_ON;
    }
}

stream_wrapper_register('suspending', SuspendingWrapper::class);
stream_filter_register('starting', StartingFilter::class);

$fp = fopen('suspending://', 'r');
$fiber = new Fiber(fn() => fread($fp, 8192));
$fiber->start();
var_dump(fread($fp, 8192));
$fiber->resume();
var_dump($fiber->getReturn());

/* The filter starts the fiber between two reads of one fill. */
$fp = fopen('suspending://', 'r');
stream_filter_append($fp, 'starting', STREAM_FILTER_READ);
$fiber = new Fiber(fn() => fread($fp, 8192));
var_dump(fread($fp, 8192));
var_dump(fread($fp, 8192));
$fiber->resume();
var_dump($fiber->getReturn());
?>
--EXPECTF--
Warning: fread(): Cannot read from the stream while it is being read in %s on line %d
bool(false)
string(5) "fiber"
string(4) "main"

Warning: fread(): Cannot read from the stream while it is being read in %s on line %d
bool(false)
string(5) "fiber"
