<?php

namespace Apache2Handler;

class Response
{
    const HEADER_SEPARATOR = "\r\n\r\n";

    /**
     * Tester instance
     * @var Tester
     */
    private Tester $tester;

    /**
     * @var string|null
     */
    private ?string $rawData;

    /**
     * Data received after this response
     *
     * @var string
     */
    private string $remainingData = '';

    /**
     * @var int|null
     */
    private ?int $status = null;

    /**
     * @var array
     */
    private array $headers = [];

    /**
     * @var string
     */
    private string $body = '';

    /**
     * @var bool
     */
    private bool $valid = false;

    /**
     * @var bool
     */
    private bool $expectInvalid;

    /**
     * @param Tester      $tester
     * @param string|null $data
     * @param bool        $expectInvalid
     * @param bool        $noBody Whether the response has no body.
     */
    public function __construct(Tester $tester, ?string $data = null, bool $expectInvalid = false, bool $noBody = false)
    {
        $this->tester        = $tester;
        $this->rawData       = $data;
        $this->expectInvalid = $expectInvalid;

        $this->processData($noBody);
    }

    /**
     * Expect response status.
     *
     * @param int $status Expected status.
     *
     * @return Response
     */
    public function expectStatus(int $status): Response
    {
        if ($this->checkIfValid() && $status !== $this->status) {
            $this->error("Status is expected to be $status but the actual value is $this->status");
        }

        return $this;
    }

    /**
     * @param string|array $body
     *
     * @return Response
     */
    public function expectBody(string|array $body): Response
    {
        if ($multiLine = is_array($body)) {
            $body = implode("\n", $body);
        }

        if ($this->checkIfValid() && $body !== trim($this->body)) {
            if ($multiLine) {
                $this->error(
                    "==> The expected body:\n$body\n" .
                    "==> does not match the actual body:\n$this->body"
                );
            } else {
                $this->error(
                    "The expected body '$body' does not match actual body '$this->body'"
                );
            }
        }

        return $this;
    }

    /**
     * Expect body pattern in the response.
     *
     * @param string $pattern Expected body RegExp pattern.
     *
     * @return Response
     */
    public function expectBodyPattern(string $pattern): Response
    {
        if ($this->checkIfValid() && ! preg_match($pattern, $this->body)) {
            $this->error("The expected body pattern $pattern does not match actual body '$this->body'");
        }

        return $this;
    }

    /**
     * Expect that the response has empty body
     *
     * @return Response
     */
    public function expectEmptyBody(): Response
    {
        return $this->expectBody('');
    }

    /**
     * Expect header in the response.
     *
     * @param string $name  Header name.
     * @param string $value Header value.
     *
     * @return Response
     */
    public function expectHeader(string $name, string $value): Response
    {
        if ($this->checkIfValid()) {
            $header = $this->getHeader($name);
            if ($header === null) {
                $this->error("The header $name is not present");
            } elseif ($header !== $value) {
                $this->error("The header $name value '$header' is not the same as '$value'");
            }
        }

        return $this;
    }

    /**
     * Expect no such header in the response.
     *
     * @param string $name Header name.
     *
     * @return Response
     */
    public function expectNoHeader(string $name): Response
    {
        if ($this->checkIfValid() && $this->getHeader($name) !== null) {
            $this->error("The header $name is present with value '{$this->getHeader($name)}'");
        }

        return $this;
    }

    /**
     * Get response status.
     *
     * @return int|null
     */
    public function getStatus(): ?int
    {
        return $this->status;
    }

    /**
     * Get response header.
     *
     * @param string $name Header name.
     *
     * @return string|null
     */
    public function getHeader(string $name): ?string
    {
        return $this->headers[strtolower($name)] ?? null;
    }

    /**
     * Get response body.
     *
     * @return string|null
     */
    public function getBody(): ?string
    {
        return $this->checkIfValid() ? $this->body : null;
    }

    /**
     * Print raw body.
     */
    public function dumpBody()
    {
        var_dump($this->getBody());
    }

    /**
     * Print raw body.
     */
    public function printBody()
    {
        echo $this->getBody() . "\n";
    }

    /**
     * Get data received after this response.
     *
     * @return string
     */
    public function getRemainingData(): string
    {
        return $this->remainingData;
    }

    /**
     * Debug response output
     */
    public function debugOutput(): void
    {
        echo ">>> Response\n";
        echo "---------------------------------------\n";
        echo $this->rawData . "\n";
        echo "---------------------------------------\n\n";
    }

    /**
     * Emit error message
     *
     * @param string $message
     *
     * @return bool
     */
    private function error(string $message): bool
    {
        return $this->tester->error($message);
    }

    /**
     * Check if the response is valid and if not emit error message
     *
     * @return bool
     */
    private function checkIfValid(): bool
    {
        if ($this->valid) {
            return true;
        }

        if ( ! $this->expectInvalid) {
            $this->expectInvalid = true;
            $this->error("The response is invalid: $this->rawData");
        }

        return false;
    }

    /**
     * Process data and set validity, status, headers and body
     *
     * @param bool $noBody
     */
    private function processData(bool $noBody): void
    {
        if (is_null($this->rawData) || ! str_contains($this->rawData, self::HEADER_SEPARATOR)) {
            return;
        }
        list ($rawHeaders, $data) = explode(self::HEADER_SEPARATOR, $this->rawData, 2);

        $headerRows = explode("\r\n", $rawHeaders);
        if ( ! preg_match('|^HTTP/1\.[01] (\d{3})|', array_shift($headerRows), $matches)) {
            return;
        }
        $this->status = (int)$matches[1];
        foreach ($headerRows as $headerRow) {
            $colonPosition = strpos($headerRow, ':');
            if ($colonPosition === false) {
                return;
            }
            $this->headers[strtolower(substr($headerRow, 0, $colonPosition))] = trim(
                substr($headerRow, $colonPosition + 1)
            );
        }

        $this->valid = true;
        if ($noBody || $this->status < 200 || $this->status === 204 || $this->status === 304) {
            $this->remainingData = $data;
        } elseif (stripos($this->getHeader('Transfer-Encoding') ?? '', 'chunked') !== false) {
            while (preg_match('/^([0-9a-fA-F]+)[^\r]*\r\n/', $data, $matches)) {
                $chunkLength = hexdec($matches[1]);
                $chunkData   = substr($data, strlen($matches[0]), $chunkLength);
                $data        = (string)substr($data, strlen($matches[0]) + $chunkLength + 2);
                if ($chunkLength === 0) {
                    break;
                }
                $this->body .= $chunkData;
            }
            $this->remainingData = $data;
        } elseif ($this->getHeader('Content-Length') !== null) {
            $contentLength       = (int)$this->getHeader('Content-Length');
            $this->body          = substr($data, 0, $contentLength);
            $this->remainingData = (string)substr($data, $contentLength);
        } else {
            $this->body = $data;
        }
    }
}
