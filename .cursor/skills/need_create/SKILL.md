---
name: need_create
description: Generate a structured Software Requirements Specification (SRS) from user input. Use when the user asks to create requirements docs, product requirement documents, requirement specs, or "需求规格说明书".
---

# Need Create

## Purpose

Turn user input into a complete, consistent, and review-ready requirement specification document.

## When To Use

Use this skill when the user asks for:
- Requirement specification / SRS / PRD drafting
- Converting ideas into formal requirements
- Completing a standard requirements template
- Clarifying scope, constraints, and acceptance criteria

## Workflow

1. Understand the input context:
   - Business goal
   - Target users
   - Core scenario
   - Constraints (time, budget, compliance, platform)
2. Confirm the output document option:
   - `markdown` (default, inline response)
   - `docx` (Word document file)
   - `pdf` (PDF document file)
3. If output type is `docx` or `pdf`, confirm file naming rule before final output.
4. Check missing key information and ask concise follow-up questions only when necessary.
5. If some details are still unknown, make explicit assumptions and mark them as `Assumption`.
6. Produce the SRS in the exact output format below.
7. Ensure requirements are testable, unambiguous, and traceable.

## Writing Rules

- Use clear and measurable wording; avoid vague terms like "better", "fast", "user-friendly" without metrics.
- Separate functional requirements and non-functional requirements.
- Every functional requirement should include an ID (`FR-001`, `FR-002`, ...).
- Every non-functional requirement should include an ID (`NFR-001`, `NFR-002`, ...).
- Include acceptance criteria for major features.
- Explicitly list out-of-scope items to prevent scope creep.
- Keep terminology consistent throughout the document.

## Output Format

Output in Markdown and follow this structure:

```markdown
# 需求规格说明书（SRS）

## 1. 文档信息
- 文档版本：
- 创建日期：
- 作者：
- 相关方：

## 2. 背景与目标
### 2.1 背景
### 2.2 业务目标
### 2.3 成功指标（可量化）

## 3. 范围
### 3.1 In Scope
### 3.2 Out of Scope

## 4. 用户与角色
| 角色 | 描述 | 核心诉求 |
|---|---|---|
|  |  |  |

## 5. 业务流程 / 用户旅程
1.
2.
3.

## 6. 功能需求（Functional Requirements）
### FR-001 功能名称
- 描述：
- 前置条件：
- 触发条件：
- 主流程：
- 异常流程：
- 业务规则：
- 优先级：Must/Should/Could
- 验收标准（Acceptance Criteria）：
  - Given ...
  - When ...
  - Then ...

## 7. 非功能需求（Non-Functional Requirements）
- NFR-001 性能：
- NFR-002 可用性：
- NFR-003 安全性：
- NFR-004 可维护性：
- NFR-005 兼容性：

## 8. 数据需求
### 8.1 核心实体
### 8.2 数据字典（可选）
| 字段 | 类型 | 说明 | 约束 |
|---|---|---|---|
|  |  |  |  |

## 9. 接口与集成需求
- 外部系统：
- API 要求：
- 错误码与重试策略：

## 10. 约束与依赖
- 技术约束：
- 合规约束：
- 外部依赖：

## 11. 风险与应对
| 风险 | 影响 | 概率 | 应对措施 |
|---|---|---|---|
|  |  |  |  |

## 12. 里程碑与交付
- M1：
- M2：
- M3：

## 13. 待确认问题（Open Questions）
- Q1：
- Q2：

## 14. 假设（Assumptions）
- A1：
- A2：
```

## Quality Checklist

Before final output, verify:
- Requirements are specific and testable.
- No contradictions between sections.
- All major user goals map to at least one requirement.
- Non-functional requirements include measurable targets where possible.
- Open questions and assumptions are explicitly listed.

## Output Document Options

- If user does not specify output type, use `markdown`.
- If user asks for Word file, generate content first, then output as `.docx`.
- If user asks for PDF file, generate content first, then output as `.pdf`.
- If requested format cannot be generated in the current environment, return Markdown first and clearly explain the limitation and next conversion step.

## File Naming Convention Options

- For `docx`/`pdf`, support custom naming rule selection.
- If user does not specify a naming rule, use:
  - `SRS_<project_name>_<YYYYMMDD>.<ext>`
- Recommended variables:
  - `<project_name>`: concise project identifier in ASCII (use `-` instead of spaces)
  - `<YYYYMMDD>`: document generation date
  - `<version>`: optional document version such as `v0.1`
  - `<ext>`: `docx` or `pdf`
- Optional naming templates:
  - `SRS_<project_name>_<YYYYMMDD>.<ext>`
  - `SRS_<project_name>_<version>_<YYYYMMDD>.<ext>`
  - `<project_name>_SRS_<YYYYMMDD>.<ext>`
- If required naming metadata is missing, ask one concise question before exporting.



## Example Trigger Phrases

- "帮我写需求规格说明书"
- "把这个想法整理成 SRS"
- "给我一个完整 PRD/SRS 模板并填充内容"
- "根据以下需求生成正式文档"
- "输出成 Word 文档"
- "导出为 PDF"
- "按 SRS_项目名_YYYYMMDD 命名导出"
