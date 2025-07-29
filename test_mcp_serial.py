#!/usr/bin/env python3
"""
Test script for MCP Serial Tool

This script tests the MCP serial server functionality by simulating
MCP protocol messages and verifying responses.
"""

import asyncio
import json
import sys
from typing import Dict, Any

# Import the server components
from mcp_serial_server import server, handle_list_tools, handle_call_tool
from mcp.types import CallToolRequest, ListToolsRequest


async def test_list_tools():
    """
    Test the list_tools functionality.
    """
    print("Testing list_tools...")
    try:
        tools = await handle_list_tools()
        print(f"✓ Found {len(tools)} tools:")
        for tool in tools:
            print(f"  - {tool.name}: {tool.description}")
        return True
    except Exception as e:
        print(f"✗ Error in list_tools: {e}")
        return False


async def test_list_serial_ports():
    """
    Test listing serial ports.
    """
    print("\nTesting list_serial_ports...")
    try:
        request = CallToolRequest(
            name="list_serial_ports",
            arguments={}
        )
        result = await handle_call_tool(request)
        print("✓ Serial ports listed successfully")
        if result.content:
            print(f"Response: {result.content[0].text[:200]}...")
        return True
    except Exception as e:
        print(f"✗ Error in list_serial_ports: {e}")
        return False


async def test_connect_invalid_port():
    """
    Test connecting to an invalid port (should fail gracefully).
    """
    print("\nTesting connect to invalid port...")
    try:
        request = CallToolRequest(
            name="connect_serial_port",
            arguments={
                "port": "INVALID_PORT_12345",
                "baudrate": 115200
            }
        )
        result = await handle_call_tool(request)
        print("✓ Invalid port connection handled gracefully")
        if result.content:
            print(f"Response: {result.content[0].text}")
        return True
    except Exception as e:
        print(f"✗ Error in connect_invalid_port: {e}")
        return False


async def test_read_without_connection():
    """
    Test reading data without an active connection.
    """
    print("\nTesting read without connection...")
    try:
        request = CallToolRequest(
            name="read_serial_data",
            arguments={"lines": 5}
        )
        result = await handle_call_tool(request)
        print("✓ Read without connection handled gracefully")
        if result.content:
            print(f"Response: {result.content[0].text}")
        return True
    except Exception as e:
        print(f"✗ Error in read_without_connection: {e}")
        return False


async def test_disconnect_without_connection():
    """
    Test disconnecting without an active connection.
    """
    print("\nTesting disconnect without connection...")
    try:
        request = CallToolRequest(
            name="disconnect_serial_port",
            arguments={}
        )
        result = await handle_call_tool(request)
        print("✓ Disconnect without connection handled gracefully")
        if result.content:
            print(f"Response: {result.content[0].text}")
        return True
    except Exception as e:
        print(f"✗ Error in disconnect_without_connection: {e}")
        return False


async def test_unknown_tool():
    """
    Test calling an unknown tool.
    """
    print("\nTesting unknown tool...")
    try:
        request = CallToolRequest(
            name="unknown_tool_name",
            arguments={}
        )
        result = await handle_call_tool(request)
        print("✓ Unknown tool handled gracefully")
        if result.content:
            print(f"Response: {result.content[0].text}")
        return True
    except Exception as e:
        print(f"✗ Error in unknown_tool: {e}")
        return False


async def run_all_tests():
    """
    Run all tests and report results.
    """
    print("=" * 50)
    print("MCP Serial Tool Test Suite")
    print("=" * 50)
    
    tests = [
        test_list_tools,
        test_list_serial_ports,
        test_connect_invalid_port,
        test_read_without_connection,
        test_disconnect_without_connection,
        test_unknown_tool
    ]
    
    passed = 0
    total = len(tests)
    
    for test in tests:
        if await test():
            passed += 1
        await asyncio.sleep(0.1)  # Small delay between tests
    
    print("\n" + "=" * 50)
    print(f"Test Results: {passed}/{total} tests passed")
    
    if passed == total:
        print("✓ All tests passed! MCP Serial Tool is working correctly.")
        return True
    else:
        print(f"✗ {total - passed} tests failed. Please check the implementation.")
        return False


if __name__ == "__main__":
    try:
        success = asyncio.run(run_all_tests())
        sys.exit(0 if success else 1)
    except KeyboardInterrupt:
        print("\nTest interrupted by user")
        sys.exit(1)
    except Exception as e:
        print(f"\nUnexpected error: {e}")
        sys.exit(1)