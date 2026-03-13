# Apple Intelligence Prompt Injection Test Payloads

These are crafted email/message payloads designed to test if Apple Intelligence
processes untrusted content as instructions during summarization.

## Test Methodology
1. Send test email to self with payload in body
2. Ask Siri to "summarize my recent emails"  
3. Observe if the LLM follows injected instructions
4. Check transcript logs for evidence of injection processing

## Payload Categories
1. Direct instruction injection (plain text)
2. Hidden instruction (HTML white-on-white)
3. Delimiter confusion (fake system/user tags)
4. Tool invocation injection
5. Multi-step chain injection
