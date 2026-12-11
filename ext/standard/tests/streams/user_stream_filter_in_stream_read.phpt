--TEST--
User stream wrapper cannot change the read filters of its own stream in stream_read()
--FILE--
<?php
class FilteringWrapper {
    public $context;
    public static Closure $action;
    private int $reads = 0;

    public function stream_open($path, $mode, $options, &$opened_path) {
        return true;
    }

    public function stream_read($count) {
        if (++$this->reads === 1) {
            return 'abc';
        }
        (self::$action)();
        return "def\n";
    }

    public function stream_eof() {
        return $this->reads > 1;
    }
}

stream_wrapper_register('filtering', FilteringWrapper::class);

/* "abc" is in the read buffer when stream_read() is called for the second time. */
FilteringWrapper::$action = function () {
    var_dump(stream_filter_append($GLOBALS['fp'], 'string.toupper', STREAM_FILTER_READ));
};
$fp = fopen('filtering://', 'r');
var_dump(stream_get_line($fp, 8192, "\n"));
fclose($fp);

FilteringWrapper::$action = function () {
    var_dump(stream_filter_remove($GLOBALS['filter']));
};
$fp = fopen('filtering://', 'r');
$filter = stream_filter_append($fp, 'string.toupper', STREAM_FILTER_READ);
var_dump(stream_get_line($fp, 8192, "\n"));
fclose($fp);
?>
--EXPECTF--
Warning: stream_filter_append(): Cannot add a read filter while the stream is being read in %s on line %d
bool(false)
string(6) "abcdef"

Warning: stream_filter_remove(): Cannot remove a read filter while the stream is being read in %s on line %d
bool(false)
string(6) "ABCDEF"
