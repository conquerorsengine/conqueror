#include "BehaviorTree.h"

namespace Conqueror
{
    NodeStatus BTSelector::Tick(Blackboard* blackboard)
    {
        for (auto& child : m_Children)
        {
            NodeStatus status = child->Tick(blackboard);
            if (status != NodeStatus::Failure)
            {
                return status; // On Success or Running, return right away.
            }
        }
        return NodeStatus::Failure; // Fails if all children fail.
    }

    NodeStatus BTSequence::Tick(Blackboard* blackboard)
    {
        for (auto& child : m_Children)
        {
            NodeStatus status = child->Tick(blackboard);
            if (status != NodeStatus::Success)
            {
                return status; // On Failure or Running, return right away.
            }
        }
        return NodeStatus::Success; // Succeeds if all children succeed.
    }
}
