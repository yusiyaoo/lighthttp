#!/bin/bash
# =============================================
# LightHTTP - Comprehensive Test Script
# =============================================

SERVER="./bin/lighthttp"
CONF="conf/server.conf"
PORT=8080
HOST="http://localhost:${PORT}"
PASS=0
FAIL=0

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color
BOLD='\033[1m'

print_header() {
    echo ""
    echo -e "${BOLD}=============================================="
    echo "  $1"
    echo -e "==============================================${NC}"
}

test_case() {
    local desc="$1"
    local expected="$2"
    local url="$3"
    local method="${4:-GET}"

    local http_code=$(curl -s -o /dev/null -w "%{http_code}" -X "$method" "$url" 2>/dev/null)

    if [ "$http_code" == "$expected" ]; then
        echo -e "  ${GREEN}✓${NC} $desc -> $http_code (expected $expected)"
        PASS=$((PASS + 1))
    else
        echo -e "  ${RED}✗${NC} $desc -> $http_code (expected $expected)"
        FAIL=$((FAIL + 1))
    fi
}

# Check if server binary exists
if [ ! -f "$SERVER" ]; then
    echo -e "${YELLOW}Server binary not found. Building...${NC}"
    make all
fi

print_header "LightHTTP Server Test Suite"

# Start server in background
echo -e "Starting server on port ${PORT}..."
$SERVER "$CONF" &
SERVER_PID=$!
sleep 1

# Check if server started
if ! kill -0 $SERVER_PID 2>/dev/null; then
    echo -e "${RED}Failed to start server${NC}"
    exit 1
fi

echo -e "Server PID: $SERVER_PID"

# ============================================
# Test 1: Basic HTTP Methods
# ============================================
print_header "1. Basic HTTP Methods"
test_case "GET / (index)" "200" "${HOST}/"
test_case "GET /test.html" "200" "${HOST}/test.html"
test_case "GET /nonexistent" "404" "${HOST}/nonexistent.html"
test_case "HEAD /" "200" "${HOST}/" "HEAD"
test_case "PUT / (not allowed)" "501" "${HOST}/" "PUT"

# ============================================
# Test 2: Static File Serving
# ============================================
print_header "2. Static File Serving"
test_case "CSS file" "200" "${HOST}/style.css"
test_case "JavaScript file" "200" "${HOST}/script.js"
test_case "Plain text file" "200" "${HOST}/sample.txt"
test_case "HTML with correct MIME" "200" "${HOST}/test.html"

# ============================================
# Test 3: Directory Listing
# ============================================
print_header "3. Directory Operations"
test_case "CGI directory" "200" "${HOST}/cgi-bin/"
test_case "Docs directory" "200" "${HOST}/docs/"

# ============================================
# Test 4: HTTP Headers Check
# ============================================
print_header "4. HTTP Response Headers"
echo -n "  Server header: "
SERVER_HEADER=$(curl -s -I "${HOST}/" 2>/dev/null | grep -i "^Server:" || echo "NOT FOUND")
echo "$SERVER_HEADER"

echo -n "  Content-Type: "
CT=$(curl -s -I "${HOST}/" 2>/dev/null | grep -i "^Content-Type:" || echo "NOT FOUND")
echo "$CT"

echo -n "  Date header: "
DATE_HDR=$(curl -s -I "${HOST}/" 2>/dev/null | grep -i "^Date:" || echo "NOT FOUND")
echo "$DATE_HDR"

# ============================================
# Test 5: CGI Scripts
# ============================================
print_header "5. CGI Script Testing"
if command -v python3 &> /dev/null; then
    test_case "Python CGI (no params)" "200" "${HOST}/cgi-bin/test.py"
    test_case "Python CGI (with params)" "200" "${HOST}/cgi-bin/test.py?name=Linux"
else
    echo -e "  ${YELLOW}⚠${NC} Python3 not found, skipping CGI tests"
fi

test_case "Bash CGI (system info)" "200" "${HOST}/cgi-bin/info.sh"

# ============================================
# Test 6: Error Pages
# ============================================
print_header "6. Error Page Content"
echo -n "  404 page contains '404': "
curl -s "${HOST}/notfound" 2>/dev/null | grep -q "404" && \
    echo -e "${GREEN}YES${NC}" || echo -e "${RED}NO${NC}"

echo -n "  403 page contains 'Forbidden': "
# Test a file outside root (should be blocked)
curl -s "${HOST}/../Makefile" 2>/dev/null | grep -q "Forbidden" && \
    echo -e "${GREEN}YES${NC}" || echo -e "${RED}NO${NC}"

# ============================================
# Test 7: Security
# ============================================
print_header "7. Security Tests"
echo -n "  Directory traversal blocked: "
# Attempt to access ../ (directory traversal)
curl -s -o /dev/null -w "%{http_code}" "${HOST}/../Makefile" 2>/dev/null
echo ""

echo -n "  Path normalization: "
# Double slashes
curl -s -o /dev/null -w "%{http_code}" "${HOST}//test.html" 2>/dev/null
echo ""

# ============================================
# Test 8: Concurrency Test (quick)
# ============================================
print_header "8. Concurrency (10 parallel requests)"

CONCURRENT_RESULTS=$(mktemp)
for i in $(seq 1 10); do
    curl -s -o /dev/null -w "%{http_code}\n" "${HOST}/" >> "$CONCURRENT_RESULTS" &
done
wait

SUCCESS_COUNT=$(grep -c "200" "$CONCURRENT_RESULTS" 2>/dev/null || echo 0)
echo "  Concurrent requests: ${SUCCESS_COUNT}/10 returned 200"
rm -f "$CONCURRENT_RESULTS"

# ============================================
# Summary
# ============================================
print_header "Test Summary"

TOTAL=$((PASS + FAIL))
echo -e "  ${GREEN}Passed:${NC} $PASS"
echo -e "  ${RED}Failed:${NC} $FAIL"
echo "  Total:  $TOTAL"
echo ""

if [ $FAIL -eq 0 ]; then
    echo -e "  ${GREEN}${BOLD}✓ All tests passed!${NC}"
else
    echo -e "  ${RED}${BOLD}✗ Some tests failed${NC}"
fi

# Stop server
echo ""
echo -n "Stopping server (PID: $SERVER_PID)... "
kill $SERVER_PID 2>/dev/null
wait $SERVER_PID 2>/dev/null
echo "Done"

exit $FAIL
