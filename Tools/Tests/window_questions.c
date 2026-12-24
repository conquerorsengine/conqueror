#include <GLFW/glfw3.h>
#include <stdio.h>
#define T(name, ...) { double t=glfwGetTime(); for(int i=0;i<N;++i){ __VA_ARGS__; } printf("%-28s %8.2f us\n", name, (glfwGetTime()-t)/N*1e6); }
int main(void){ const int N=1000; if(!glfwInit()) return 1; glfwWindowHint(GLFW_CLIENT_API,GLFW_NO_API); GLFWwindow* w=glfwCreateWindow(800,600,"b",0,0); if(!w) return 2; glfwPollEvents();
 int a,b,c,d; float x,y; double mx,my; GLFWgamepadstate gs; int n; GLFWmonitor** m=glfwGetMonitors(&n); printf("%d monitors\n",n); GLFWcursor* cur=glfwCreateStandardCursor(GLFW_ARROW_CURSOR);
 T("glfwGetWindowSize", glfwGetWindowSize(w,&a,&b)) T("glfwGetFramebufferSize", glfwGetFramebufferSize(w,&a,&b)) T("glfwGetMonitorPos", glfwGetMonitorPos(m[0],&a,&b)) T("glfwGetVideoMode", glfwGetVideoMode(m[0]))
 T("glfwGetMonitorWorkarea", glfwGetMonitorWorkarea(m[0],&a,&b,&c,&d)) T("glfwGetMonitorContentScale", glfwGetMonitorContentScale(m[0],&x,&y)) T("glfwGetWindowAttrib focus", glfwGetWindowAttrib(w,GLFW_FOCUSED)) T("glfwGetWindowAttrib hover", glfwGetWindowAttrib(w,GLFW_HOVERED))
 T("glfwGetWindowPos", glfwGetWindowPos(w,&a,&b)) T("glfwGetCursorPos", glfwGetCursorPos(w,&mx,&my)) T("glfwSetCursor", glfwSetCursor(w,cur)) T("glfwSetInputMode cursor", glfwSetInputMode(w,GLFW_CURSOR,GLFW_CURSOR_NORMAL)) T("glfwGetGamepadState 1", glfwGetGamepadState(0,&gs)) T("glfwPollEvents", glfwPollEvents())
 fflush(stdout); return 0; }
