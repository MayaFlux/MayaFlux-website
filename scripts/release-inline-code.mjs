export default function releaseInlineCode() {
  function transform(node) {
    if (node.type === 'inlineCode') {
      return {
        type: 'mdxJsxTextElement',
        name: 'ReleaseInlineCode',
        attributes: [{ type: 'mdxJsxAttribute', name: 'code', value: node.value }],
        children: [],
      };
    }
    if (node.children) node.children = node.children.map(transform);
    return node;
  }

  return (tree, file) => {
    if (/(?:^|[/\\])src[/\\]content[/\\]releases[/\\].+\.mdx$/.test(file.path ?? '')) transform(tree);
  };
}
