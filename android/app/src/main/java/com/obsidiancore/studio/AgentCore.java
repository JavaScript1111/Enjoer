package com.obsidiancore.studio;

/**
 * JNI facade for the native (C++) agent loop. The whole ReAct cycle —
 * generate, parse tool call, execute, feed back — runs in native code so the
 * background agent does its work without the JVM on the hot path. The JVM is
 * only used for Android framework glue (Service, notification, mic/TTS),
 * GitHub HTTP API calls and this bridge.
 */
final class AgentCore {
    /** Implemented by AgentRuntime; called from native code. */
    interface Bridge {
        // Token-callback contract expected by the native generator
        void onToken(String tokenPiece);
        void onPrefillProgress(int done, int total);

        // Agent progress events
        void onStatus(String status);
        void onStreamToken(String tok);
        void onCodeMessage(String title, String lang, String code);
        void onBlocked(String toolName, String reason);
        void onAssistantMessage(String message);
        void onError(String error);
        void onRepoChanged();

        /** Native loop appends every message to the JVM-side history. */
        void onHistoryMessage(String role, String content);

        /** Tool execution for GitHub API operations (needs HTTPS + token). Output text, errors included. */
        String executeTool(String name, String argsJson);

        /** Commit+push current workspace changes; returns a status string. */
        String autoPush(String shortMsg);
    }

    static {
        System.loadLibrary("obsidian_ai");
    }

    static native int nativePing();

    /**
     * Runs the agent loop natively. Returns "OK", "STOPPED", "MAX_STEPS" or an error string.
     * roles/contents: the base message list (system prompt first, then the trimmed history
     * with the new user message appended) — native code extends it internally and mirrors
     * every appended message back via Bridge.onHistoryMessage.
     */
    static native String nativeRunAgent(String[] roles, String[] contents,
                                        int maxSteps, float temperature, int coolDelayMs, int maxTokens,
                                        String workdir, String userMessage, boolean hasToken, Bridge bridge);
}
